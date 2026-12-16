/*
 * deadlock.c
 * --------------------------------------------------------------------------
 * Kaynak takip tablosu ve kilitlenme dedektörünün gerçekleştirimi
 * (yöntemin açıklaması için deadlock.h dosyasına bakınız).
 *
 * Kilit sırası (kendi altyapımızın kilitlenmemesi için):
 *     tampon mutex'i  ->  kt_kilidi  ->  log kilidi
 * kt_kilidi tutulurken hiçbir tampon mutex'i alınmaz.
 * --------------------------------------------------------------------------
 */
#include "deadlock.h"
#include "buffer.h"
#include "logger.h"
#include "common/utils.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Bir iş parçacığı bu süreden uzun bloke kalırsa uyarı verilir (ms). */
#define UZUN_BLOKE_ESIGI_MS 1000.0
/* Kilitlenme raporlanmadan önce aynı kümenin kaç ardışık turda görülmesi gerekir. */
#define ONAY_TUR_SAYISI 2

#define BIT(i) (1ULL << (i))

/* İş parçacığı başına takip bilgisi. */
typedef struct {
    BeklemeDurumu durum;
    int bekledigi;          /* beklenen kaynak/tampon indeksi        */
    int tutulan_kilit;      /* şu an tuttuğu mutex sayısı            */
    int eleman_tutuyor;     /* tampondan alıp henüz yazamadığı eleman */
    uint64_t bekleme_bas_ns;
    int uzun_bildirildi;
} IpDurumu;

/* ---- Paylaşılan tablo (kt_kilidi ile korunur) ---- */
static pthread_mutex_t kt_kilidi = PTHREAD_MUTEX_INITIALIZER;
static const Yapilandirma *yap;
static Tampon *tamponlar;
static int ip_sayisi, tampon_sayisi;
static IpDurumu ipd[MAKS_IS_PARCACIGI];
static int sahip[MAKS_TAMPON];                                   /* kilit sahibi, -1: boşta */
static unsigned char uretir[MAKS_IS_PARCACIGI][MAKS_TAMPON];     /* i, t tamponuna üretir mi */
static unsigned char tuketir[MAKS_IS_PARCACIGI][MAKS_TAMPON];    /* i, t tamponundan tüketir mi */

/* Kurban bayrakları iş parçacıkları tarafından kilitsiz okunur -> atomic. */
static atomic_int kurban[MAKS_IS_PARCACIGI];

/* Kaynak çekişmesi istatistikleri. */
static long cekisme_toplam[MAKS_TAMPON];
static int  cekisme_maks[MAKS_TAMPON];
static long cekisme_ornek;

/* Dedektör durumu. */
static pthread_t dedektor_tid;
static atomic_int dedektor_calisiyor;
static int dedektor_periyot_ms;
static DedektorOzeti ozet;

/* ================================================================== */
/* Kaynak takip tablosu                                                */
/* ================================================================== */

void kt_baslat(const Yapilandirma *y, Tampon *t)
{
    pthread_mutex_lock(&kt_kilidi);
    yap = y;
    tamponlar = t;
    ip_sayisi = y->is_parcacigi_sayisi;
    tampon_sayisi = y->tampon_sayisi;
    memset(ipd, 0, sizeof ipd);
    memset(uretir, 0, sizeof uretir);
    memset(tuketir, 0, sizeof tuketir);
    for (int k = 0; k < MAKS_TAMPON; k++) sahip[k] = -1;
    for (int i = 0; i < ip_sayisi; i++) {
        const IsParcacigiAyari *a = &y->is_parcaciklari[i];
        for (int k = 0; k < a->cikti_sayisi; k++) uretir[i][a->ciktilar[k]] = 1;
        for (int k = 0; k < a->girdi_sayisi; k++) tuketir[i][a->girdiler[k]] = 1;
        atomic_init(&kurban[i], 0);
    }
    pthread_mutex_unlock(&kt_kilidi);
}

void kt_kilit_bekliyor(int ip, int kaynak)
{
    pthread_mutex_lock(&kt_kilidi);
    ipd[ip].durum = DURUM_KILIT_BEKLIYOR;
    ipd[ip].bekledigi = kaynak;
    ipd[ip].bekleme_bas_ns = simdi_ns();
    ipd[ip].uzun_bildirildi = 0;
    pthread_mutex_unlock(&kt_kilidi);
}

void kt_kilit_vazgecti(int ip)
{
    pthread_mutex_lock(&kt_kilidi);
    ipd[ip].durum = DURUM_CALISIYOR;
    pthread_mutex_unlock(&kt_kilidi);
}

void kt_kilit_alindi(int ip, int kaynak)
{
    pthread_mutex_lock(&kt_kilidi);
    sahip[kaynak] = ip;
    ipd[ip].tutulan_kilit++;
    ipd[ip].durum = DURUM_CALISIYOR;
    pthread_mutex_unlock(&kt_kilidi);
}

void kt_kilit_birakildi(int ip, int kaynak)
{
    pthread_mutex_lock(&kt_kilidi);
    if (sahip[kaynak] == ip) sahip[kaynak] = -1;
    if (ipd[ip].tutulan_kilit > 0) ipd[ip].tutulan_kilit--;
    pthread_mutex_unlock(&kt_kilidi);
}

void kt_kosul_bekliyor(int ip, int tampon, BeklemeDurumu durum, int kilit_birakiliyor)
{
    pthread_mutex_lock(&kt_kilidi);
    /* pthread_cond_wait mutex'i bıraktığı için tabloda da sahiplik kalkar. */
    if (kilit_birakiliyor && sahip[tampon] == ip) {
        sahip[tampon] = -1;
        ipd[ip].tutulan_kilit--;
    }
    ipd[ip].durum = durum;
    ipd[ip].bekledigi = tampon;
    ipd[ip].bekleme_bas_ns = simdi_ns();
    ipd[ip].uzun_bildirildi = 0;
    pthread_mutex_unlock(&kt_kilidi);
}

void kt_kosul_bitti(int ip, int tampon, int kilit_geri_alindi)
{
    pthread_mutex_lock(&kt_kilidi);
    if (kilit_geri_alindi) {
        sahip[tampon] = ip;
        ipd[ip].tutulan_kilit++;
    }
    ipd[ip].durum = DURUM_CALISIYOR;
    pthread_mutex_unlock(&kt_kilidi);
}

void kt_eleman_tutuyor(int ip, int var_mi)
{
    pthread_mutex_lock(&kt_kilidi);
    ipd[ip].eleman_tutuyor = var_mi;
    pthread_mutex_unlock(&kt_kilidi);
}

int kt_kilit_sahibi(int kaynak)
{
    pthread_mutex_lock(&kt_kilidi);
    int s = sahip[kaynak];
    pthread_mutex_unlock(&kt_kilidi);
    return s;
}

const char *kt_ip_adi(int ip)
{
    if (!yap || ip < 0 || ip >= ip_sayisi) return "-";
    return yap->is_parcaciklari[ip].ad; /* yapılandırma çalışma boyunca değişmez */
}

int  kt_kurban_mi(int ip)      { return atomic_load(&kurban[ip]); }
void kt_kurban_temizle(int ip) { atomic_store(&kurban[ip], 0); }

void kt_bitti(int ip)
{
    pthread_mutex_lock(&kt_kilidi);
    ipd[ip].durum = DURUM_BITTI;
    pthread_mutex_unlock(&kt_kilidi);
}

void kt_cekisme(int tampon, double *ortalama_bekleyen, int *maks_bekleyen)
{
    pthread_mutex_lock(&kt_kilidi);
    *ortalama_bekleyen = cekisme_ornek ? (double)cekisme_toplam[tampon] / cekisme_ornek : 0.0;
    *maks_bekleyen = cekisme_maks[tampon];
    pthread_mutex_unlock(&kt_kilidi);
}

/* ================================================================== */
/* Dedektör: analiz (çağıran kt_kilidi'ni TUTAR)                       */
/* ================================================================== */

static int bloke_mu(int i)
{
    BeklemeDurumu d = ipd[i].durum;
    return d == DURUM_KILIT_BEKLIYOR || d == DURUM_BOS_BEKLIYOR || d == DURUM_DOLU_BEKLIYOR;
}

/* i iş parçacığı, aday kümesi dışındaki biri sayesinde ilerleyebilir mi? */
static int ilerleyebilir_mi(int i, uint64_t aday)
{
    int t = ipd[i].bekledigi;
    switch (ipd[i].durum) {
    case DURUM_KILIT_BEKLIYOR: {
        int s = sahip[t];
        /* Kilit boşta veya sahibi bloke değilse kilit er geç bırakılır. */
        return s < 0 || !(aday & BIT(s));
    }
    case DURUM_BOS_BEKLIYOR:
        if (atomic_load(&tamponlar[t].adet) > 0) return 1;  /* eleman zaten gelmiş */
        for (int j = 0; j < ip_sayisi; j++)
            if (j != i && uretir[j][t] && !(aday & BIT(j)) && ipd[j].durum != DURUM_BITTI)
                return 1;  /* bloke olmayan bir üretici var */
        return 0;
    case DURUM_DOLU_BEKLIYOR:
        if (atomic_load(&tamponlar[t].adet) < tamponlar[t].kapasite) return 1;
        for (int j = 0; j < ip_sayisi; j++)
            if (j != i && tuketir[j][t] && !(aday & BIT(j)) && ipd[j].durum != DURUM_BITTI)
                return 1;  /* bloke olmayan bir tüketici var */
        return 0;
    default:
        return 1;
    }
}

/* Sabit nokta yöntemiyle hiçbir zaman ilerleyemeyecek iş parçacıklarını bulur. */
static uint64_t kilitlenmis_kumeyi_bul(void)
{
    uint64_t aday = 0;
    for (int i = 0; i < ip_sayisi; i++)
        if (bloke_mu(i)) aday |= BIT(i);

    int degisti = 1;
    while (degisti && aday) {
        degisti = 0;
        for (int i = 0; i < ip_sayisi; i++) {
            if ((aday & BIT(i)) && ilerleyebilir_mi(i, aday)) {
                aday &= ~BIT(i);
                degisti = 1;
            }
        }
    }
    return aday;
}

/* t tamponunu üreten (uret=1) veya tüketen (uret=0) iş parçacıklarının adlarını yazar. */
static void iliskili_adlar(int t, int uret, char *cikis, size_t boyut)
{
    cikis[0] = '\0';
    for (int j = 0; j < ip_sayisi; j++) {
        if (uret ? uretir[j][t] : tuketir[j][t]) {
            if (cikis[0]) strncat(cikis, ",", boyut - strlen(cikis) - 1);
            strncat(cikis, kt_ip_adi(j), boyut - strlen(cikis) - 1);
        }
    }
}

/* Kilitlenmiş kümeyi Bekleme Grafiği ve döngü zincirleriyle kullanıcıya gösterir. */
static void kilitlenmeyi_raporla(uint64_t kume)
{
    int adet = 0;
    for (int i = 0; i < ip_sayisi; i++) adet += (kume & BIT(i)) != 0;

    log_yaz(LOG_OZET, "!!! KİLİTLENME TESPİT EDİLDİ (#%ld): %d iş parçacığı ilerleyemiyor",
            ozet.kilitlenme_sayisi + ozet.cozulemeyen + 1, adet);
    log_yaz(LOG_OZET, "    Bekleme grafiği (wait-for graph) kenarları:");

    for (int i = 0; i < ip_sayisi; i++) {
        if (!(kume & BIT(i))) continue;
        int t = ipd[i].bekledigi;
        double sure = (double)(simdi_ns() - ipd[i].bekleme_bas_ns) / 1e6;
        char adlar[256];
        switch (ipd[i].durum) {
        case DURUM_KILIT_BEKLIYOR:
            log_yaz(LOG_OZET, "      %-4s --[%s kilidi]--> %s   (tuttuğu kilit: %d, %.0f ms)",
                    kt_ip_adi(i), tamponlar[t].ad, kt_ip_adi(sahip[t]),
                    ipd[i].tutulan_kilit, sure);
            break;
        case DURUM_BOS_BEKLIYOR:
            iliskili_adlar(t, 1, adlar, sizeof adlar);
            log_yaz(LOG_OZET, "      %-4s --[%s boş]--> {%s}   (%.0f ms)",
                    kt_ip_adi(i), tamponlar[t].ad, adlar, sure);
            break;
        case DURUM_DOLU_BEKLIYOR:
            iliskili_adlar(t, 0, adlar, sizeof adlar);
            log_yaz(LOG_OZET, "      %-4s --[%s dolu]--> {%s}   (elinde eleman: %s, %.0f ms)",
                    kt_ip_adi(i), tamponlar[t].ad, adlar,
                    ipd[i].eleman_tutuyor ? "var" : "yok", sure);
            break;
        default:
            break;
        }
    }

    /* Kilit kenarlarında döngüsel beklemeyi (circular wait) bul: her kilit
     * bekleyenin tek bir giden kenarı (kilidin sahibi) olduğundan zinciri
     * izlemek yeterlidir. */
    uint64_t ziyaret = 0;
    for (int bas = 0; bas < ip_sayisi; bas++) {
        if (!(kume & BIT(bas)) || (ziyaret & BIT(bas)) || ipd[bas].durum != DURUM_KILIT_BEKLIYOR)
            continue;
        int yol[MAKS_IS_PARCACIGI], uzunluk = 0;
        uint64_t yol_maske = 0;
        int cur = bas;
        while (cur >= 0 && (kume & BIT(cur)) && !(yol_maske & BIT(cur)) && !(ziyaret & BIT(cur))
               && ipd[cur].durum == DURUM_KILIT_BEKLIYOR) {
            yol[uzunluk++] = cur;
            yol_maske |= BIT(cur);
            cur = sahip[ipd[cur].bekledigi];
        }
        ziyaret |= yol_maske;
        if (cur >= 0 && (yol_maske & BIT(cur))) {
            /* cur'dan başlayan kısım bir döngüdür */
            char zincir[512] = "";
            int basla = 0;
            while (yol[basla] != cur) basla++;
            for (int k = basla; k < uzunluk; k++) {
                char parca[64];
                snprintf(parca, sizeof parca, "%s -[%s]-> ", kt_ip_adi(yol[k]),
                         tamponlar[ipd[yol[k]].bekledigi].ad);
                strncat(zincir, parca, sizeof zincir - strlen(zincir) - 1);
            }
            strncat(zincir, kt_ip_adi(cur), sizeof zincir - strlen(zincir) - 1);
            log_yaz(LOG_OZET, "    Döngüsel bekleme: %s", zincir);
        }
    }

    /* Kaynak çekişmesi: kilitlenmiş kümede her tamponu bekleyen sayısı. */
    for (int t = 0; t < tampon_sayisi; t++) {
        int bekleyen = 0;
        for (int i = 0; i < ip_sayisi; i++)
            if ((kume & BIT(i)) && ipd[i].bekledigi == t) bekleyen++;
        if (bekleyen)
            log_yaz(LOG_OZET, "    Kaynak çekişmesi: %s -> %d iş parçacığı bekliyor, sahibi: %s, doluluk %d/%d",
                    tamponlar[t].ad, bekleyen, kt_ip_adi(sahip[t]),
                    atomic_load(&tamponlar[t].adet), tamponlar[t].kapasite);
    }
}

/* Kümeden çözüm için bir kurban seçer: en çok kaynak tutan (kilit veya
 * eleman), eşitlikte indeksi büyük olan (en son tanımlanan). Kaynak tutan
 * yoksa -1 döner (kurbanın bırakacağı bir şey olmadığından çözülemez). */
static int kurban_sec(uint64_t kume)
{
    int secilen = -1, en_iyi = 0;
    for (int i = 0; i < ip_sayisi; i++) {
        if (!(kume & BIT(i))) continue;
        int puan = ipd[i].tutulan_kilit * 2 + ipd[i].eleman_tutuyor;
        if (puan > 0 && puan >= en_iyi) {
            en_iyi = puan;
            secilen = i;
        }
    }
    return secilen;
}

/* Bir dedektör turu: çekişme örneği, uzun bloke kontrolü, kilitlenme analizi. */
static void dedektor_turu(uint64_t *onceki, int *onay, uint64_t *cozulemeyen_kume)
{
    pthread_mutex_lock(&kt_kilidi);
    ozet.analiz_sayisi++;

    /* 1) Kaynak çekişmesi örneklemesi */
    cekisme_ornek++;
    for (int t = 0; t < tampon_sayisi; t++) {
        int bekleyen = 0;
        for (int i = 0; i < ip_sayisi; i++)
            if (bloke_mu(i) && ipd[i].bekledigi == t) bekleyen++;
        cekisme_toplam[t] += bekleyen;
        if (bekleyen > cekisme_maks[t]) cekisme_maks[t] = bekleyen;
        if (bekleyen >= 2)
            log_yaz(LOG_DETAY, "Çekişme: %s kaynağını %d iş parçacığı bekliyor", tamponlar[t].ad, bekleyen);
    }

    /* 2) Uzun süre bloke kalan iş parçacıkları */
    for (int i = 0; i < ip_sayisi; i++) {
        if (!bloke_mu(i) || ipd[i].uzun_bildirildi) continue;
        double sure = (double)(simdi_ns() - ipd[i].bekleme_bas_ns) / 1e6;
        if (sure >= UZUN_BLOKE_ESIGI_MS) {
            ipd[i].uzun_bildirildi = 1;
            ozet.uzun_bloke_uyarisi++;
            const char *neden = ipd[i].durum == DURUM_KILIT_BEKLIYOR ? "kilidi"
                              : ipd[i].durum == DURUM_BOS_BEKLIYOR ? "boş" : "dolu";
            log_yaz(LOG_OLAY, "UYARI: %s %.0f ms'dir bloke (%s %s)",
                    kt_ip_adi(i), sure, tamponlar[ipd[i].bekledigi].ad, neden);
        }
    }

    /* 3) Kilitlenme analizi */
    uint64_t kume = kilitlenmis_kumeyi_bul();
    if (!kume) {
        *onceki = 0;
        *onay = 0;
        *cozulemeyen_kume = 0;
    } else if (atomic_load(&sistem_calisiyor)) {
        /* Anlık geçişleri kilitlenme sanmamak için aynı küme ONAY_TUR_SAYISI
         * ardışık turda görülmelidir. */
        *onay = (kume == *onceki) ? *onay + 1 : 1;
        *onceki = kume;

        if (*onay >= ONAY_TUR_SAYISI && kume != *cozulemeyen_kume) {
            kilitlenmeyi_raporla(kume);
            int k = kurban_sec(kume);
            if (k >= 0) {
                ozet.kilitlenme_sayisi++;
                atomic_store(&kurban[k], 1);
                log_yaz(LOG_OZET, "    Çözüm: %s kurban seçildi; tuttuğu kaynakları bırakıp geri çekilecek",
                        kt_ip_adi(k));
                *cozulemeyen_kume = 0;
            } else {
                ozet.cozulemeyen++;
                log_yaz(LOG_OZET, "    Kurban seçilemedi: hiçbir iş parçacığı kaynak tutmuyor (kalıcı bloke)");
                *cozulemeyen_kume = kume; /* aynı durumu tekrar tekrar raporlama */
            }
            *onay = 0;
        }
    }
    pthread_mutex_unlock(&kt_kilidi);
}

static void *dedektor_calis(void *arg)
{
    (void)arg;
    uint64_t onceki = 0, cozulemeyen_kume = 0;
    int onay = 0;
    while (atomic_load(&dedektor_calisiyor)) {
        uyku_ms(dedektor_periyot_ms);
        dedektor_turu(&onceki, &onay, &cozulemeyen_kume);
    }
    return NULL;
}

int dedektor_baslat(int periyot_ms)
{
    dedektor_periyot_ms = periyot_ms;
    memset(&ozet, 0, sizeof ozet);
    atomic_store(&dedektor_calisiyor, 1);
    return pthread_create(&dedektor_tid, NULL, dedektor_calis, NULL);
}

void dedektor_durdur(void)
{
    atomic_store(&dedektor_calisiyor, 0);
    pthread_join(dedektor_tid, NULL);
}

void dedektor_ozeti(DedektorOzeti *o)
{
    pthread_mutex_lock(&kt_kilidi);
    *o = ozet;
    pthread_mutex_unlock(&kt_kilidi);
}
