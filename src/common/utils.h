/*
 * utils.h
 * --------------------------------------------------------------------------
 * Projenin her yerinde kullanılan küçük yardımcı fonksiyonlar:
 *   - zaman ölçümü (monoton saat, nanosaniye çözünürlük)
 *   - milisaniye cinsinden uyuma
 *   - pthread zaman aşımlı çağrıları için mutlak bitiş zamanı hesaplama
 *   - iş parçacığına özel basit rastgele sayı üreteci
 *   - CPU süresi ölçümü
 *   - programın genel "çalışıyor" bayrağı
 *
 * Kod öncelikle Linux (POSIX) için yazılmıştır; Windows/MinGW altında da
 * derlenebilmesi için birkaç yerde #ifdef _WIN32 ile alternatif kullanılır.
 * --------------------------------------------------------------------------
 */
#ifndef UTILS_H
#define UTILS_H

#include <stdint.h>
#include <time.h>
#include <stdatomic.h>

/* Program genelinde paylaşılan "sistem çalışıyor mu?" bayrağı.
 * Ana iş parçacığı süre dolduğunda (veya Ctrl+C geldiğinde) bunu 0 yapar;
 * tüm üretici/tüketici döngüleri bu bayrağı kontrol ederek sonlanır.
 * atomic_int kullanıldığı için ayrıca bir kilide gerek yoktur. */
extern atomic_int sistem_calisiyor;

/* Programın başlangıç anından itibaren geçen süre (nanosaniye). */
uint64_t simdi_ns(void);

/* Programın başlangıç anından itibaren geçen süre (milisaniye, ondalıklı). */
double simdi_ms(void);

/* Zaman ölçümünün başlangıç noktasını ayarlar (main içinde bir kez çağrılır). */
void zaman_baslat(void);

/* Verilen milisaniye kadar uyur. sleep() saniye cinsinden çalıştığı için
 * ms çözünürlüğünde nanosleep() kullanılır. */
void uyku_ms(int ms);

/* Verilen mikrosaniye kadar uyur. */
void uyku_us(int us);

/* pthread_cond_timedwait / pthread_mutex_timedlock fonksiyonları MUTLAK bir
 * bitiş zamanı (CLOCK_REALTIME) ister. Bu fonksiyon "şu andan ms sonra"
 * zamanını hesaplayıp ts içine yazar. */
void bitis_zamani_hesapla(struct timespec *ts, int ms);

/* İş parçacığına özel (thread-safe) basit rastgele sayı üreteci.
 * rand() ortak durum kullandığı için iş parçacıkları arasında güvenli
 * değildir; her iş parçacığı kendi tohumunu (durum) tutar. */
uint32_t rastgele(uint32_t *durum);

/* Sürecin şu ana kadar harcadığı toplam CPU süresi (kullanıcı+çekirdek), saniye. */
double cpu_suresi_sn(void);

/* Çevrimiçi işlemci çekirdeği sayısı. */
long cekirdek_sayisi(void);

/* Platforma özel zamanlayıcı hazırlığı (Windows'ta 1 ms çözünürlük ister). */
void zamanlayici_hazirla(void);
void zamanlayici_birak(void);

#endif /* UTILS_H */
