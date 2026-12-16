/*
 * buffer.h
 * --------------------------------------------------------------------------
 * Paylaşılan sınırlı tampon (bounded buffer) ve senkronizasyon katmanı.
 *
 * Her tampon dairesel (circular) bir dizidir ve şu senkronizasyon
 * araçlarıyla korunur:
 *   - kilit       (pthread_mutex_t): karşılıklı dışlama; tamponun iç
 *                  durumuna (bas/son/adet) aynı anda tek iş parçacığı erişir.
 *   - bos_degil   (pthread_cond_t) : tampon boşken tüketiciler burada bekler.
 *   - dolu_degil  (pthread_cond_t) : tampon doluyken üreticiler burada bekler.
 *
 * Koşul değişkenleri sayesinde bekleyen iş parçacıkları CPU harcamaz
 * (meşgul bekleme / busy waiting yoktur).
 *
 * Tüm kilit alma ve bekleme işlemleri kilitlenme dedektörüne (deadlock.h)
 * bildirilir; dedektör "kim neyi tutuyor / kim neyi bekliyor" tablosunu
 * buradan öğrenir.
 * --------------------------------------------------------------------------
 */
#ifndef BUFFER_H
#define BUFFER_H

#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>

#include "is_parcacigi.h"

/* Tamponda saklanan eleman: değer + tampona girdiği an (gecikme ölçümü için). */
typedef struct {
    int deger;
    uint64_t giris_ns;
} Eleman;

typedef struct Tampon {
    char ad[AD_UZUNLUGU];
    int indeks;                 /* dedektör tablosundaki kaynak numarası */
    Eleman *veri;               /* dairesel dizi                          */
    int kapasite;
    int bas;                    /* bir sonraki çıkarılacak elemanın yeri  */
    int son;                    /* bir sonraki eklenecek elemanın yeri    */
    atomic_int adet;            /* mevcut eleman sayısı (dedektör kilitsiz okuyabilsin diye atomic) */

    pthread_mutex_t kilit;
    pthread_cond_t bos_degil;
    pthread_cond_t dolu_degil;

    /* Kilit altında güncellenir; ana iş parçacığının durum satırı kilitsiz
     * okuyabilsin diye atomic tanımlıdır. */
    atomic_long toplam_eklenen;
    atomic_long toplam_cikarilan;
} Tampon;

/* İşlem sonuçları. */
typedef enum {
    TAMPON_TAMAM = 0,    /* işlem başarılı                                         */
    TAMPON_DURDU,        /* sistem kapanıyor; iş parçacığı döngüden çıkmalı         */
    TAMPON_IPTAL         /* dedektör bu iş parçacığını kilitlenme kurbanı seçti      */
} TamponSonuc;

/* Tamponu oluşturur / yok eder. */
int  tampon_olustur(Tampon *t, const char *ad, int kapasite, int indeks);
void tampon_yok_et(Tampon *t);

/* Kilit altında çağrılması gereken durum sorguları. */
int tampon_dolu_mu(const Tampon *t);
int tampon_bos_mu(const Tampon *t);

/* Tek tamponlu işlemler:
 *   tampon_ekle : tampon doluysa yer açılana kadar bekler, sonra ekler.
 *   tampon_cikar: tampon boşsa eleman gelene kadar bekler, sonra çıkarır. */
TamponSonuc tampon_ekle(Tampon *t, int deger, IsParcacigi *ip);
TamponSonuc tampon_cikar(Tampon *t, Eleman *e, IsParcacigi *ip);

/* Çoklu tamponlu tüketim (Deney 3): tamponların kilitleri dizideki
 * SIRAYLA ve İÇ İÇE alınır, hepsinde eleman varsa her birinden bir eleman
 * çıkarılır. Farklı iş parçacıkları aynı kilitleri ters sırada alırsa
 * döngüsel bekleme (kilitlenme) oluşabilir. */
TamponSonuc tampon_coklu_cikar(Tampon **tamponlar, int n, Eleman *elemanlar, IsParcacigi *ip);

/* Bekleyen tüm iş parçacıklarını uyandırır (kapanışta kullanılır). */
void tampon_herkesi_uyandir(Tampon *t);

#endif /* BUFFER_H */
