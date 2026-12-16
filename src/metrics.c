/*
 * metrics.c
 * --------------------------------------------------------------------------
 * Performans raporunun hesaplanması ve yazdırılması.
 * Bu fonksiyon tüm iş parçacıkları pthread_join ile sonlandıktan SONRA
 * çağrılır; bu yüzden metrikler kilitsiz okunabilir.
 * --------------------------------------------------------------------------
 */
#include "metrics.h"
#include "deadlock.h"
#include "logger.h"
#include "common/utils.h"

#include <stdio.h>
#include <string.h>

#define NS_MS(x) ((double)(x) / 1e6)

/* Bölme işleminde sıfıra bölmeyi önler. */
static double oran(double pay, double payda) { return payda > 0 ? pay / payda : 0.0; }

static const char *tur_adi(const IsParcacigiAyari *a)
{
    if (a->girdi_sayisi == 0) return "uretici";
    if (a->cikti_sayisi == 0) return a->girdi_sayisi > 1 ? "tuketici*" : "tuketici";
    return "ara";
}

void performans_raporu(const Yapilandirma *y, const IsParcacigi *ipler,
                       const Tampon *tamponlar, double sure, double cpu,
                       const char *yapilandirma_adi, const char *csv_yolu)
{
    long top_uretilen = 0, top_tuketilen = 0, top_atilan = 0, top_kurban = 0;
    long top_kilit = 0, top_bloke = 0;
    uint64_t top_kilit_ns = 0, top_bloke_ns = 0, top_gecikme_ns = 0;

    log_yaz(LOG_OZET, "==================== PERFORMANS RAPORU ====================");
    log_yaz(LOG_OZET, "Yapılandırma: %s   gerçek süre: %.2f sn", yapilandirma_adi, sure);

    /* ---- İş parçacığı tablosu ---- */
    log_yaz(LOG_OZET, "%-5s %-9s %8s %8s %6s %6s %10s %7s %11s %7s",
            "Ad", "Tur", "Uretilen", "Tuketln", "Atilan", "Kurban",
            "KilitOrtMs", "Bloke#", "BlokeTopMs", "Bloke%");
    for (int i = 0; i < y->is_parcacigi_sayisi; i++) {
        const Metrik *m = &ipler[i].metrik;
        log_yaz(LOG_OZET, "%-5s %-9s %8ld %8ld %6ld %6ld %10.3f %7ld %11.1f %6.1f%%",
                ipler[i].ayar->ad, tur_adi(ipler[i].ayar), m->uretilen, m->tuketilen,
                m->atilan, m->kurban_sayisi,
                oran(NS_MS(m->kilit_bekleme_ns), (double)m->kilit_alma_sayisi),
                m->bloke_sayisi, NS_MS(m->bloke_ns),
                100.0 * oran(NS_MS(m->bloke_ns), sure * 1000.0));

        top_uretilen += m->uretilen;
        top_tuketilen += m->tuketilen;
        top_atilan += m->atilan;
        top_kurban += m->kurban_sayisi;
        top_kilit += m->kilit_alma_sayisi;
        top_kilit_ns += m->kilit_bekleme_ns;
        top_bloke += m->bloke_sayisi;
        top_bloke_ns += m->bloke_ns;
        top_gecikme_ns += m->eleman_gecikme_ns;
    }

    /* ---- Tampon tablosu ---- */
    log_yaz(LOG_OZET, "%-6s %5s %9s %9s %8s %12s %12s",
            "Tampon", "Kap", "Eklenen", "Cikarilan", "SonAdet", "OrtBekleyen", "MaksBekleyen");
    for (int t = 0; t < y->tampon_sayisi; t++) {
        double ort; int maks;
        kt_cekisme(t, &ort, &maks);
        log_yaz(LOG_OZET, "%-6s %5d %9ld %9ld %8d %12.2f %12d",
                tamponlar[t].ad, tamponlar[t].kapasite,
                atomic_load(&tamponlar[t].toplam_eklenen),
                atomic_load(&tamponlar[t].toplam_cikarilan),
                atomic_load(&tamponlar[t].adet), ort, maks);
    }

    /* ---- Özet metrikler ---- */
    DedektorOzeti d;
    dedektor_ozeti(&d);
    int n = y->is_parcacigi_sayisi;

    double verim = oran((double)top_tuketilen, sure);
    double ort_kilit_ms = oran(NS_MS(top_kilit_ns), (double)top_kilit);
    double ort_bloke_ms = oran(NS_MS(top_bloke_ns), (double)top_bloke);
    double ort_eleman_ms = oran(NS_MS(top_gecikme_ns), (double)top_tuketilen);
    double ort_islem_bekleme_ms = oran(NS_MS(top_kilit_ns + top_bloke_ns),
                                       (double)(top_uretilen + top_tuketilen));
    double bloke_orani = 100.0 * oran(NS_MS(top_bloke_ns), sure * 1000.0 * n);
    long cekirdek = cekirdek_sayisi();
    double cpu_yuzde = 100.0 * oran(cpu, sure);
    double kilitlenme_dk = oran((double)d.kilitlenme_sayisi * 60.0, sure);

    log_yaz(LOG_OZET, "-----------------------------------------------------------");
    log_yaz(LOG_OZET, "Toplam üretim (tampona ekleme)       : %ld", top_uretilen);
    log_yaz(LOG_OZET, "Toplam tüketim (tampondan alma)      : %ld", top_tuketilen);
    log_yaz(LOG_OZET, "Verim (throughput)                   : %.2f eleman/sn", verim);
    log_yaz(LOG_OZET, "Ortalama kilit bekleme süresi        : %.4f ms (%ld kilit alma)", ort_kilit_ms, top_kilit);
    log_yaz(LOG_OZET, "Ortalama bloke süresi (olay başına)  : %.3f ms (%ld olay)", ort_bloke_ms, top_bloke);
    log_yaz(LOG_OZET, "Ortalama işlem başına bekleme        : %.3f ms", ort_islem_bekleme_ms);
    log_yaz(LOG_OZET, "Ortalama eleman tamponda bekleme     : %.3f ms", ort_eleman_ms);
    log_yaz(LOG_OZET, "Toplam bloke süresi / oranı          : %.1f ms / %.1f%% (iş parçacığı başına ortalama)",
            NS_MS(top_bloke_ns), bloke_orani);
    log_yaz(LOG_OZET, "CPU kullanımı                        : %.1f%% (tek çekirdek = 100%%, %ld çekirdek)",
            cpu_yuzde, cekirdek);
    log_yaz(LOG_OZET, "Kilitlenme sayısı / sıklığı          : %ld / %.2f dk^-1", d.kilitlenme_sayisi, kilitlenme_dk);
    log_yaz(LOG_OZET, "Çözülemeyen kalıcı bloke             : %ld", d.cozulemeyen);
    log_yaz(LOG_OZET, "Kurban sayısı / atılan eleman        : %ld / %ld", top_kurban, top_atilan);
    log_yaz(LOG_OZET, "Uzun bloke uyarısı                   : %ld", d.uzun_bloke_uyarisi);
    log_yaz(LOG_OZET, "Dedektör analiz turu                 : %ld", d.analiz_sayisi);
    log_yaz(LOG_OZET, "===========================================================");

    /* ---- CSV çıktısı ---- */
    if (csv_yolu) {
        FILE *f = fopen(csv_yolu, "r");
        int yeni = (f == NULL);
        if (f) fclose(f);
        f = fopen(csv_yolu, "a");
        if (!f) {
            log_yaz(LOG_OZET, "CSV dosyası açılamadı: %s", csv_yolu);
            return;
        }
        if (yeni)
            fprintf(f, "yapilandirma,sure_sn,is_parcacigi,uretim,tuketim,verim_sn,"
                       "ort_kilit_ms,ort_bloke_ms,ort_islem_bekleme_ms,ort_eleman_ms,"
                       "bloke_orani_yuzde,cpu_yuzde,kilitlenme,kilitlenme_dk,cozulemeyen,atilan\n");
        fprintf(f, "%s,%.2f,%d,%ld,%ld,%.2f,%.4f,%.3f,%.3f,%.3f,%.2f,%.2f,%ld,%.2f,%ld,%ld\n",
                yapilandirma_adi, sure, n, top_uretilen, top_tuketilen, verim,
                ort_kilit_ms, ort_bloke_ms, ort_islem_bekleme_ms, ort_eleman_ms,
                bloke_orani, cpu_yuzde, d.kilitlenme_sayisi, kilitlenme_dk,
                d.cozulemeyen, top_atilan);
        fclose(f);
        log_yaz(LOG_OZET, "Sonuçlar CSV dosyasına eklendi: %s", csv_yolu);
    }
}
