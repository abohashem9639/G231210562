/*
 * config.h
 * --------------------------------------------------------------------------
 * Yapılandırma dosyası ayrıştırıcısı (Configuration Parser).
 *
 * Desteklenen satır biçimleri (boşluklar yok sayılır, "//" veya "#"
 * sonrası yorumdur):
 *
 *   A[22]        -> A adlı paylaşılan tamponun kapasitesi 22
 *   t:20         -> çalışma süresi 20 saniye
 *   P1>A         -> P1 üreticisi A tamponuna üretir
 *   A>C1         -> C1 tüketicisi A tamponundan tüketir
 *   B>C3>A       -> C3, B'den tüketir ve A'ya üretir (ara iş parçacığı)
 *   P1:2         -> P1'in periyodu 2 ms
 *
 * Proje kapsamında eklenen uzantı (Deney 3 için):
 *   A+B>C1       -> C1, A ve B kilitlerini BU SIRAYLA iç içe alır ve her
 *                   ikisinden birer eleman tüketir.
 *   B+A>C2       -> C2 aynı kilitleri TERS sırada alır. A+B ve B+A
 *                   tüketicilerinin birlikte çalışması döngüsel bekleme
 *                   (circular wait) yani kilitlenme oluşturur.
 *
 * Satırların sırası önemli değildir: dosya üç geçişte okunur (önce
 * tampon ve süre tanımları, sonra bağlantılar, en son zamanlamalar).
 * Zamanlaması yazılmamış iş parçacıkları için 10 ms varsayılır (uyarı verilir).
 * --------------------------------------------------------------------------
 */
#ifndef CONFIG_H
#define CONFIG_H

#define MAKS_TAMPON        16   /* en fazla tampon sayısı            */
#define MAKS_IS_PARCACIGI  64   /* en fazla iş parçacığı sayısı      */
#define MAKS_BAGLANTI       4   /* bir iş parçacığının en fazla girdi/çıktı tamponu */
#define AD_UZUNLUGU        16   /* tampon / iş parçacığı adı uzunluğu */

/* Bir paylaşılan tamponun yapılandırması. */
typedef struct {
    char ad[AD_UZUNLUGU];
    int kapasite;
} TamponAyari;

/* Bir iş parçacığının yapılandırması.
 * girdi_sayisi == 0  -> saf üretici
 * cikti_sayisi == 0  -> saf tüketici
 * ikisi de > 0       -> ara iş parçacığı (tüketir + üretir)
 * girdi_sayisi > 1   -> çoklu kilit alan tüketici (kilitler listelenen sırayla alınır) */
typedef struct {
    char ad[AD_UZUNLUGU];
    int girdiler[MAKS_BAGLANTI];   /* tüketilen tamponların indeksleri */
    int girdi_sayisi;
    int ciktilar[MAKS_BAGLANTI];   /* üretilen tamponların indeksleri  */
    int cikti_sayisi;
    int periyot_ms;                /* üretim / işleme süresi (ms)      */
} IsParcacigiAyari;

/* Tüm yapılandırma. */
typedef struct {
    TamponAyari tamponlar[MAKS_TAMPON];
    int tampon_sayisi;
    IsParcacigiAyari is_parcaciklari[MAKS_IS_PARCACIGI];
    int is_parcacigi_sayisi;
    int sure_sn;                   /* çalışma süresi (saniye)          */
} Yapilandirma;

/* Dosyayı okuyup y içine doldurur. Başarılıysa 0, hata varsa -1 döner;
 * hata mesajı (satır numarasıyla) stderr'e yazılır. */
int yapilandirma_oku(const char *dosya_yolu, Yapilandirma *y);

/* Yapılandırmayı okunabilir biçimde ekrana/loga yazar. */
void yapilandirma_yazdir(const Yapilandirma *y);

#endif /* CONFIG_H */
