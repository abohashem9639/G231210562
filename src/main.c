/*
 * main.c
 * --------------------------------------------------------------------------
 * Programın giriş noktası.
 *
 * Kullanım:
 *   ./uretici_tuketici [secenekler] <yapilandirma_dosyasi>
 *
 * Seçenekler:
 *   -v N      ekran log seviyesi  (0: özet, 1: +üretim/tüketim [varsayılan],
 *                                  2: +kilit olayları, 3: +ayrıntı)
 *   -d N      dosya log seviyesi  (varsayılan 2)
 *   -l DOSYA  log dosyası         (varsayılan: cikti.log)
 *   -c DOSYA  sonuçların ekleneceği CSV dosyası (varsayılan: yok)
 *   -t SN     yapılandırmadaki süreyi geçersiz kılar (deneme amaçlı)
 *   -h        yardım
 *
 * Akış:
 *   1. yapılandırmayı oku ve doğrula
 *   2. tamponları ve iş parçacığı bağlamlarını oluştur
 *   3. kilitlenme dedektörünü başlat
 *   4. tüm üretici/tüketici iş parçacıklarını başlat
 *   5. t saniye boyunca periyodik durum satırı yaz
 *   6. durdurma bayrağını indir, bekleyenleri uyandır, iş parçacıklarını join et
 *   7. performans raporunu yaz, kaynakları serbest bırak
 * --------------------------------------------------------------------------
 */
#include "buffer.h"
#include "config.h"
#include "deadlock.h"
#include "is_parcacigi.h"
#include "logger.h"
#include "metrics.h"
#include "common/utils.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEDEKTOR_PERIYOT_MS 100   /* dedektör kaç ms'de bir analiz yapar  */
#define DURUM_ARALIGI_MS   5000   /* ekrana durum satırı yazma aralığı     */

static Yapilandirma yap;                      /* büyük yapılar statik bellekte */
static Tampon tamponlar[MAKS_TAMPON];
static IsParcacigi ipler[MAKS_IS_PARCACIGI];

/* Ctrl+C: programı düzgün (raporla birlikte) sonlandırmak için yalnızca
 * bayrağı indiririz. atomic_store sinyal işleyicisinde güvenlidir
 * (kilitsiz atomic). */
static void sinyal_isleyici(int s)
{
    (void)s;
    atomic_store(&sistem_calisiyor, 0);
}

static void kullanim(const char *prog)
{
    fprintf(stderr,
            "Kullanim: %s [-v N] [-d N] [-l log] [-c csv] [-t sn] <yapilandirma>\n"
            "  -v N  ekran log seviyesi (0-3, varsayilan 1)\n"
            "  -d N  dosya log seviyesi (0-3, varsayilan 2)\n"
            "  -l    log dosyasi (varsayilan cikti.log)\n"
            "  -c    sonuclarin eklenecegi CSV dosyasi\n"
            "  -t    calisma suresini gecersiz kil (sn)\n",
            prog);
}

/* Yol içinden dosya adını alır: "configs/deney1.cfg" -> "deney1.cfg" */
static const char *dosya_adi(const char *yol)
{
    const char *a = strrchr(yol, '/');
    const char *b = strrchr(yol, '\\');
    if (b > a) a = b;
    return a ? a + 1 : yol;
}

/* Periyodik durum satırı: tampon doluluk oranları ve toplam ilerleme. */
static void durum_yaz(int gecen_sn)
{
    char satir[512];
    int n = snprintf(satir, sizeof satir, "DURUM [%3d sn]", gecen_sn);
    for (int t = 0; t < yap.tampon_sayisi && n < (int)sizeof satir; t++)
        n += snprintf(satir + n, sizeof satir - n, "  %s %d/%d (giren %ld, çıkan %ld)",
                      tamponlar[t].ad, atomic_load(&tamponlar[t].adet), tamponlar[t].kapasite,
                      atomic_load(&tamponlar[t].toplam_eklenen),
                      atomic_load(&tamponlar[t].toplam_cikarilan));
    DedektorOzeti d;
    dedektor_ozeti(&d);
    if (n < (int)sizeof satir)
        snprintf(satir + n, sizeof satir - n, "  kilitlenme: %ld", d.kilitlenme_sayisi);
    log_yaz(LOG_OZET, "%s", satir);
}

int main(int argc, char **argv)
{
    int ekran_seviye = LOG_OLAY, dosya_seviye = LOG_KILIT, sure_gecersiz = 0;
    const char *log_yolu = "cikti.log", *csv_yolu = NULL, *cfg_yolu = NULL;

    /* ---- Komut satırı ---- */
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        int deger_var = (i + 1 < argc);
        if (!strcmp(a, "-h")) { kullanim(argv[0]); return 0; }
        else if (!strcmp(a, "-v") && deger_var) ekran_seviye = atoi(argv[++i]);
        else if (!strcmp(a, "-d") && deger_var) dosya_seviye = atoi(argv[++i]);
        else if (!strcmp(a, "-l") && deger_var) log_yolu = argv[++i];
        else if (!strcmp(a, "-c") && deger_var) csv_yolu = argv[++i];
        else if (!strcmp(a, "-t") && deger_var) sure_gecersiz = atoi(argv[++i]);
        else if (a[0] != '-' && !cfg_yolu) cfg_yolu = a;
        else { kullanim(argv[0]); return 1; }
    }
    if (!cfg_yolu) { kullanim(argv[0]); return 1; }

    zaman_baslat();
    zamanlayici_hazirla();
    signal(SIGINT, sinyal_isleyici);

    /* ---- 1) Yapılandırma ---- */
    if (yapilandirma_oku(cfg_yolu, &yap) != 0) return 1;
    if (sure_gecersiz > 0) yap.sure_sn = sure_gecersiz;

    if (log_baslat(log_yolu, ekran_seviye, dosya_seviye) != 0)
        fprintf(stderr, "UYARI: log dosyasi acilamadi (%s), yalnizca ekrana yazilacak\n", log_yolu);
    log_yaz(LOG_OZET, "Üretici-Tüketici sistemi başlıyor: %s", cfg_yolu);
    yapilandirma_yazdir(&yap);

    /* ---- 2) Tamponlar ve bağlamlar ---- */
    for (int t = 0; t < yap.tampon_sayisi; t++) {
        if (tampon_olustur(&tamponlar[t], yap.tamponlar[t].ad, yap.tamponlar[t].kapasite, t) != 0) {
            fprintf(stderr, "Tampon olusturulamadi: %s\n", yap.tamponlar[t].ad);
            return 1;
        }
    }
    for (int i = 0; i < yap.is_parcacigi_sayisi; i++) {
        IsParcacigi *ip = &ipler[i];
        memset(ip, 0, sizeof *ip);
        ip->indeks = i;
        ip->ayar = &yap.is_parcaciklari[i];
        ip->rastgele_durum = 0x12345u * (uint32_t)(i + 1);
        for (int k = 0; k < ip->ayar->girdi_sayisi; k++) ip->girdiler[k] = &tamponlar[ip->ayar->girdiler[k]];
        for (int k = 0; k < ip->ayar->cikti_sayisi; k++) ip->ciktilar[k] = &tamponlar[ip->ayar->ciktilar[k]];
    }

    /* ---- 3) Dedektör ---- */
    kt_baslat(&yap, tamponlar);
    if (dedektor_baslat(DEDEKTOR_PERIYOT_MS) != 0) {
        fprintf(stderr, "Dedektor baslatilamadi\n");
        return 1;
    }

    /* ---- 4) İş parçacıkları ---- */
    double cpu_bas = cpu_suresi_sn();
    uint64_t bas_ns = simdi_ns();
    int baslatilan = 0;
    for (int i = 0; i < yap.is_parcacigi_sayisi; i++) {
        void *(*fn)(void *) = ipler[i].ayar->girdi_sayisi == 0 ? uretici_calis : tuketici_calis;
        if (pthread_create(&ipler[i].tid, NULL, fn, &ipler[i]) != 0) {
            fprintf(stderr, "Is parcacigi olusturulamadi: %s\n", ipler[i].ayar->ad);
            atomic_store(&sistem_calisiyor, 0);
            break;
        }
        baslatilan++;
    }

    /* ---- 5) Çalışma süresi boyunca bekle ---- */
    uint64_t bitis_ns = bas_ns + (uint64_t)yap.sure_sn * 1000000000ULL;
    uint64_t sonraki_durum = bas_ns + (uint64_t)DURUM_ARALIGI_MS * 1000000ULL;
    while (atomic_load(&sistem_calisiyor) && simdi_ns() < bitis_ns) {
        uyku_ms(50);
        if (simdi_ns() >= sonraki_durum) {
            durum_yaz((int)((simdi_ns() - bas_ns) / 1000000000ULL));
            sonraki_durum += (uint64_t)DURUM_ARALIGI_MS * 1000000ULL;
        }
    }

    /* ---- 6) Kapanış ---- */
    log_yaz(LOG_OZET, "Süre doldu, iş parçacıkları durduruluyor...");
    atomic_store(&sistem_calisiyor, 0);
    for (int t = 0; t < yap.tampon_sayisi; t++) tampon_herkesi_uyandir(&tamponlar[t]);
    for (int i = 0; i < baslatilan; i++) pthread_join(ipler[i].tid, NULL);
    double gercek_sure = (double)(simdi_ns() - bas_ns) / 1e9;
    double cpu = cpu_suresi_sn() - cpu_bas;
    dedektor_durdur();

    /* ---- 7) Rapor ve temizlik ---- */
    performans_raporu(&yap, ipler, tamponlar, gercek_sure, cpu, dosya_adi(cfg_yolu), csv_yolu);
    for (int t = 0; t < yap.tampon_sayisi; t++) tampon_yok_et(&tamponlar[t]);
    log_kapat();
    zamanlayici_birak();
    return 0;
}
