/*
 * is_parcacigi.h
 * --------------------------------------------------------------------------
 * Üretici, tüketici ve ara iş parçacıklarının ortak bağlam (context) yapısı
 * ile iş parçacığı başına tutulan performans metrikleri.
 *
 * Metrik alanlarına YALNIZCA ilgili iş parçacığının kendisi yazar; ana iş
 * parçacığı bunları pthread_join sonrasında okur. Bu nedenle metrikler için
 * ayrıca bir kilit gerekmez (paylaşım yok = yarış durumu yok).
 * --------------------------------------------------------------------------
 */
#ifndef IS_PARCACIGI_H
#define IS_PARCACIGI_H

#include <pthread.h>
#include <stdint.h>

#include "config.h"

struct Tampon; /* buffer.h içinde tanımlı */

/* İş parçacığı başına ölçülen değerler. */
typedef struct {
    long     uretilen;            /* tampona başarıyla eklenen eleman sayısı      */
    long     tuketilen;           /* tampondan başarıyla alınan eleman sayısı     */
    long     atilan;              /* kilitlenme çözümü için atılan eleman sayısı  */
    long     kurban_sayisi;       /* dedektörün bu iş parçacığını kurban seçme sayısı */

    long     kilit_alma_sayisi;   /* mutex alma sayısı                            */
    uint64_t kilit_bekleme_ns;    /* mutex'i almak için beklenen toplam süre      */

    long     bloke_sayisi;        /* dolu/boş tampon yüzünden bekleme sayısı      */
    uint64_t bloke_ns;            /* dolu/boş tampon yüzünden beklenen toplam süre */

    uint64_t eleman_gecikme_ns;   /* tüketilen elemanların tamponda bekleme süresi toplamı */
} Metrik;

/* Bir iş parçacığının çalışma bağlamı. */
typedef struct IsParcacigi {
    int indeks;                                   /* 0..n-1, dedektör tablosundaki satır no */
    const IsParcacigiAyari *ayar;                 /* yapılandırmadaki karşılığı             */
    struct Tampon *girdiler[MAKS_BAGLANTI];       /* tüketilen tamponlar                    */
    struct Tampon *ciktilar[MAKS_BAGLANTI];       /* üretilen tamponlar                     */
    pthread_t tid;
    uint32_t rastgele_durum;                      /* iş parçacığına özel rastgele tohum     */
    Metrik metrik;
} IsParcacigi;

/* İş parçacığı giriş fonksiyonları (producer.c / consumer.c). */
void *uretici_calis(void *arg);
void *tuketici_calis(void *arg);

/* Kilitlenme kurbanı seçilen iş parçacığının ortak işlemleri (producer.c):
 * sayaç artırma, kurban bayrağını temizleme ve rastgele geri çekilme. */
void geri_cekil(IsParcacigi *ip);
void kurban_islemini_bitir(IsParcacigi *ip);

#endif /* IS_PARCACIGI_H */
