/*
 * buffer.c
 * --------------------------------------------------------------------------
 * Sınırlı tampon ve senkronizasyon katmanının gerçekleştirimi
 * (genel açıklama için buffer.h dosyasına bakınız).
 *
 * Kilitleme kuralları:
 *   - Tamponun iç alanları (veri, bas, son, adet, toplam_*) YALNIZCA
 *     t->kilit tutulurken okunur/yazılır. (adet ayrıca atomic tutulur ki
 *     dedektör kilit almadan yaklaşık bir değer okuyabilsin.)
 *   - Mutex'ler doğrudan pthread_mutex_lock ile değil, zaman aşımlı
 *     deneme döngüsüyle (kilit_al) alınır. Böylece kilitlenmiş bir iş
 *     parçacığı da dedektörün "kurban" kararını veya sistemin kapanışını
 *     fark edebilir.
 *   - Koşul değişkeni beklemeleri her zaman bir while döngüsü içindedir:
 *     sahte uyanmalar (spurious wakeup) ve başka iş parçacığının elemanı
 *     önce kapması durumlarına karşı koşul yeniden kontrol edilir.
 * --------------------------------------------------------------------------
 */
#include "buffer.h"
#include "deadlock.h"
#include "logger.h"
#include "common/utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Kilit/koşul beklemelerinde kaç ms'de bir uyanıp durdurma ve kurban
 * bayraklarına bakılacağı. Küçük değer = hızlı tepki, biraz daha fazla
 * uyanma maliyeti. */
#define KILIT_DENEME_MS 20
#define KOSUL_DENEME_MS 50

/* Çoklu kilit alınırken iki kilit arasında beklenen süre (mikrosaniye).
 * Gerçek uygulamalarda iki kilit arasında yapılan bir iş temsil edilir; bu
 * süre, ters sırada kilit alan iş parçacıklarının "pencere"ye düşmesini ve
 * böylece Deney 3'te kilitlenmenin gözlemlenebilmesini kolaylaştırır. */
#ifndef KILIT_ARASI_BEKLEME_US
#define KILIT_ARASI_BEKLEME_US 2000   /* derlerken -D ile değiştirilebilir */
#endif

/* ------------------------------------------------------------------ */
/* Oluşturma / yok etme                                                */
/* ------------------------------------------------------------------ */

int tampon_olustur(Tampon *t, const char *ad, int kapasite, int indeks)
{
    memset(t, 0, sizeof *t);
    snprintf(t->ad, sizeof t->ad, "%s", ad);
    t->indeks = indeks;
    t->kapasite = kapasite;
    t->veri = calloc((size_t)kapasite, sizeof(Eleman));
    if (!t->veri) return -1;
    atomic_init(&t->adet, 0);
    if (pthread_mutex_init(&t->kilit, NULL) != 0) return -1;
    if (pthread_cond_init(&t->bos_degil, NULL) != 0) return -1;
    if (pthread_cond_init(&t->dolu_degil, NULL) != 0) return -1;
    return 0;
}

void tampon_yok_et(Tampon *t)
{
    pthread_mutex_destroy(&t->kilit);
    pthread_cond_destroy(&t->bos_degil);
    pthread_cond_destroy(&t->dolu_degil);
    free(t->veri);
    t->veri = NULL;
}

int tampon_dolu_mu(const Tampon *t) { return atomic_load(&t->adet) == t->kapasite; }
int tampon_bos_mu(const Tampon *t)  { return atomic_load(&t->adet) == 0; }

void tampon_herkesi_uyandir(Tampon *t)
{
    /* Mutex tutmadan broadcast yapmak POSIX'e göre geçerlidir; bekleyenler
     * zaten zaman aşımlı beklediği için uyandırma kaçsa bile en geç
     * KOSUL_DENEME_MS sonra durdurma bayrağını görürler. */
    pthread_cond_broadcast(&t->bos_degil);
    pthread_cond_broadcast(&t->dolu_degil);
}

/* ------------------------------------------------------------------ */
/* Dairesel dizi işlemleri (kilit TUTULURKEN çağrılır)                 */
/* ------------------------------------------------------------------ */

static void ham_ekle(Tampon *t, int deger)
{
    t->veri[t->son].deger = deger;
    t->veri[t->son].giris_ns = simdi_ns();
    t->son = (t->son + 1) % t->kapasite;
    atomic_fetch_add(&t->adet, 1);
    atomic_fetch_add(&t->toplam_eklenen, 1);
}

static Eleman ham_cikar(Tampon *t)
{
    Eleman e = t->veri[t->bas];
    t->bas = (t->bas + 1) % t->kapasite;
    atomic_fetch_sub(&t->adet, 1);
    atomic_fetch_add(&t->toplam_cikarilan, 1);
    return e;
}

/* ------------------------------------------------------------------ */
/* İzlenen kilit alma / bırakma                                        */
/* ------------------------------------------------------------------ */

/* Tamponun mutex'ini alır. Bekleme gerekiyorsa dedektöre bildirir ve
 * KILIT_DENEME_MS aralıklarla durdurma/kurban bayraklarını kontrol eder. */
static TamponSonuc kilit_al(Tampon *t, IsParcacigi *ip)
{
    const char *ad = ip->ayar->ad;
    uint64_t baslangic = simdi_ns();

    if (pthread_mutex_trylock(&t->kilit) != 0) {
        /* Kilit başkasında: bekleme durumuna geç. */
        kt_kilit_bekliyor(ip->indeks, t->indeks);
        if (log_aktif(LOG_KILIT)) {
            int sahip = kt_kilit_sahibi(t->indeks);
            log_yaz(LOG_KILIT, "İş parçacığı %s, %s kilidini bekliyor (sahibi: %s)",
                    ad, t->ad, kt_ip_adi(sahip));
        }
        for (;;) {
            struct timespec ts;
            bitis_zamani_hesapla(&ts, KILIT_DENEME_MS);
            int rc = pthread_mutex_timedlock(&t->kilit, &ts);
            if (rc == 0) break;                       /* kilit alındı */
            if (!atomic_load(&sistem_calisiyor)) {    /* sistem kapanıyor */
                kt_kilit_vazgecti(ip->indeks);
                return TAMPON_DURDU;
            }
            if (kt_kurban_mi(ip->indeks)) {           /* dedektör kurban seçti */
                kt_kilit_vazgecti(ip->indeks);
                log_yaz(LOG_OZET, "İş parçacığı %s, %s kilidini beklemekten vazgeçti (kilitlenme kurbanı)",
                        ad, t->ad);
                return TAMPON_IPTAL;
            }
        }
    }

    kt_kilit_alindi(ip->indeks, t->indeks);
    ip->metrik.kilit_alma_sayisi++;
    ip->metrik.kilit_bekleme_ns += simdi_ns() - baslangic;
    log_yaz(LOG_KILIT, "İş parçacığı %s, %s kilidini aldı", ad, t->ad);
    return TAMPON_TAMAM;
}

/* Kilidi bırakır. Log satırı, sıralama doğru görünsün diye bırakmadan önce yazılır. */
static void kilit_birak(Tampon *t, IsParcacigi *ip)
{
    kt_kilit_birakildi(ip->indeks, t->indeks);
    log_yaz(LOG_KILIT, "İş parçacığı %s, %s kilidini bıraktı", ip->ayar->ad, t->ad);
    pthread_mutex_unlock(&t->kilit);
}

/* Kilit TUTULURKEN çağrılır. Tampon doluysa (dolu_icin=1) veya boşsa
 * (dolu_icin=0) koşul değişkeninde bekler. pthread_cond_timedwait
 * beklerken mutex'i otomatik bırakır, uyanınca yeniden alır. */
static TamponSonuc kosul_bekle(Tampon *t, IsParcacigi *ip, int dolu_icin)
{
    pthread_cond_t *kosul = dolu_icin ? &t->dolu_degil : &t->bos_degil;
    uint64_t baslangic = simdi_ns();
    TamponSonuc sonuc = TAMPON_TAMAM;

    kt_kosul_bekliyor(ip->indeks, t->indeks,
                      dolu_icin ? DURUM_DOLU_BEKLIYOR : DURUM_BOS_BEKLIYOR, 1);
    log_yaz(LOG_KILIT, "İş parçacığı %s: %s %s, bekliyor (%s kilidi bırakıldı)",
            ip->ayar->ad, t->ad, dolu_icin ? "dolu" : "boş", t->ad);

    while (dolu_icin ? tampon_dolu_mu(t) : tampon_bos_mu(t)) {
        if (!atomic_load(&sistem_calisiyor)) { sonuc = TAMPON_DURDU; break; }
        if (kt_kurban_mi(ip->indeks))        { sonuc = TAMPON_IPTAL; break; }
        struct timespec ts;
        bitis_zamani_hesapla(&ts, KOSUL_DENEME_MS);
        pthread_cond_timedwait(kosul, &t->kilit, &ts);
    }

    kt_kosul_bitti(ip->indeks, t->indeks, 1);
    ip->metrik.bloke_sayisi++;
    ip->metrik.bloke_ns += simdi_ns() - baslangic;
    log_yaz(LOG_KILIT, "İş parçacığı %s uyandı, %s kilidini yeniden aldı", ip->ayar->ad, t->ad);
    return sonuc;
}

/* ------------------------------------------------------------------ */
/* Tek tamponlu işlemler                                               */
/* ------------------------------------------------------------------ */

TamponSonuc tampon_ekle(Tampon *t, int deger, IsParcacigi *ip)
{
    TamponSonuc r = kilit_al(t, ip);
    if (r != TAMPON_TAMAM) return r;

    /* ---- Kritik bölge başlangıcı ---- */
    if (tampon_dolu_mu(t)) {
        r = kosul_bekle(t, ip, 1);
        if (r != TAMPON_TAMAM) {
            kilit_birak(t, ip);
            return r;
        }
    }
    ham_ekle(t, deger);
    ip->metrik.uretilen++;
    log_yaz(LOG_OLAY, "%s üretti: %d -> %s [%d/%d]",
            ip->ayar->ad, deger, t->ad, atomic_load(&t->adet), t->kapasite);
    pthread_cond_signal(&t->bos_degil);   /* bekleyen bir tüketiciyi uyandır */
    /* ---- Kritik bölge sonu ---- */

    kilit_birak(t, ip);
    return TAMPON_TAMAM;
}

TamponSonuc tampon_cikar(Tampon *t, Eleman *e, IsParcacigi *ip)
{
    TamponSonuc r = kilit_al(t, ip);
    if (r != TAMPON_TAMAM) return r;

    /* ---- Kritik bölge başlangıcı ---- */
    if (tampon_bos_mu(t)) {
        r = kosul_bekle(t, ip, 0);
        if (r != TAMPON_TAMAM) {
            kilit_birak(t, ip);
            return r;
        }
    }
    *e = ham_cikar(t);
    ip->metrik.tuketilen++;
    ip->metrik.eleman_gecikme_ns += simdi_ns() - e->giris_ns;
    log_yaz(LOG_OLAY, "%s tüketti: %d <- %s [%d/%d]",
            ip->ayar->ad, e->deger, t->ad, atomic_load(&t->adet), t->kapasite);
    pthread_cond_signal(&t->dolu_degil);  /* bekleyen bir üreticiyi uyandır */
    /* ---- Kritik bölge sonu ---- */

    kilit_birak(t, ip);
    return TAMPON_TAMAM;
}

/* ------------------------------------------------------------------ */
/* Çoklu tamponlu tüketim (iç içe kilitler)                            */
/* ------------------------------------------------------------------ */

TamponSonuc tampon_coklu_cikar(Tampon **tamponlar, int n, Eleman *elemanlar, IsParcacigi *ip)
{
    for (;;) {
        if (!atomic_load(&sistem_calisiyor)) return TAMPON_DURDU;

        /* 1) Kilitleri listedeki SIRAYLA al; her biri alınırken öncekiler
         *    tutulmaya devam eder (hold and wait). */
        int alinan = 0;
        TamponSonuc r = TAMPON_TAMAM;
        for (int k = 0; k < n; k++) {
            r = kilit_al(tamponlar[k], ip);
            if (r != TAMPON_TAMAM) break;
            alinan++;
            if (k < n - 1) uyku_us(KILIT_ARASI_BEKLEME_US);
        }

        /* 2) Tüm kilitler alındıysa: hepsinde eleman var mı? */
        int bos_olan = -1;
        if (r == TAMPON_TAMAM) {
            for (int k = 0; k < n && bos_olan < 0; k++)
                if (tampon_bos_mu(tamponlar[k])) bos_olan = k;

            if (bos_olan < 0) {
                for (int k = 0; k < n; k++) {
                    elemanlar[k] = ham_cikar(tamponlar[k]);
                    ip->metrik.tuketilen++;
                    ip->metrik.eleman_gecikme_ns += simdi_ns() - elemanlar[k].giris_ns;
                    log_yaz(LOG_OLAY, "%s tüketti: %d <- %s [%d/%d]", ip->ayar->ad,
                            elemanlar[k].deger, tamponlar[k]->ad,
                            atomic_load(&tamponlar[k]->adet), tamponlar[k]->kapasite);
                    pthread_cond_signal(&tamponlar[k]->dolu_degil);
                }
            }
        }

        /* 3) Alınan kilitleri TERS sırada bırak. */
        for (int k = alinan - 1; k >= 0; k--)
            kilit_birak(tamponlar[k], ip);

        if (r != TAMPON_TAMAM) return r;          /* durdurma veya kurban */
        if (bos_olan < 0) return TAMPON_TAMAM;    /* tüketim başarılı      */

        /* 4) Tamponlardan biri boştu: diğer kilitler bırakıldıktan sonra
         *    yalnızca o tamponun koşul değişkeninde bekle (meşgul bekleme
         *    yapmamak için), ardından baştan dene. */
        Tampon *bos = tamponlar[bos_olan];
        r = kilit_al(bos, ip);
        if (r != TAMPON_TAMAM) return r;
        if (tampon_bos_mu(bos)) r = kosul_bekle(bos, ip, 0);
        kilit_birak(bos, ip);
        if (r != TAMPON_TAMAM) return r;
    }
}
