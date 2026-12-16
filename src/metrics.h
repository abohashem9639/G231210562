/*
 * metrics.h
 * --------------------------------------------------------------------------
 * Performans analizi: çalışma sonunda iş parçacığı ve tampon bazındaki
 * ölçümleri toplayıp raporlar.
 *
 * Ölçülen metrikler:
 *   - Verim (throughput)          : saniye başına tüketilen eleman sayısı
 *   - Ortalama bekleme süreleri   : kilit bekleme, bloke olay başına bekleme,
 *                                   elemanın tamponda bekleme süresi
 *   - İş parçacığı bloke süreleri : toplam ve çalışma süresine oranı
 *   - CPU kullanımı (isteğe bağlı): süreç CPU süresi / gerçek süre
 *   - Kilitlenme sıklığı          : tespit sayısı ve dakika başına sıklık
 *
 * Sonuçlar ekrana/log dosyasına yazılır; istenirse bir CSV dosyasına da bir
 * satır olarak eklenir (rapordaki tablolar ve grafikler için).
 * --------------------------------------------------------------------------
 */
#ifndef METRICS_H
#define METRICS_H

#include "buffer.h"
#include "config.h"
#include "is_parcacigi.h"

void performans_raporu(const Yapilandirma *y, const IsParcacigi *ipler,
                       const Tampon *tamponlar, double gercek_sure_sn,
                       double cpu_sure_sn, const char *yapilandirma_adi,
                       const char *csv_yolu);

#endif /* METRICS_H */
