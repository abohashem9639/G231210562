/*
 * deadlock.h
 * --------------------------------------------------------------------------
 * Kilitlenme (deadlock) tespit ve izleme modülü.
 *
 * İki parçadan oluşur:
 *
 * 1) KAYNAK TAKİP TABLOSU (kt_*)
 *    Her iş parçacığı kilit alırken, kilit beklerken, dolu/boş tampon
 *    yüzünden koşul değişkeninde beklerken bu tabloyu günceller. Tablo tek
 *    bir mutex ile korunur. Tabloda tutulanlar:
 *      - her kaynağın (tampon kilidinin) sahibi
 *      - her iş parçacığının durumu ve neyi beklediği
 *      - her iş parçacığının tuttuğu kilit sayısı ve elinde eleman olup olmadığı
 *
 * 2) DEDEKTÖR İŞ PARÇACIĞI
 *    Periyodik olarak tablonun anlık görüntüsünü alır ve bir Bekleme
 *    Grafiği (Wait-for Graph) kurar:
 *      - Kilit bekleyen T  ->  kilidin sahibi             (tek kenar, AND modeli)
 *      - Boş tamponu bekleyen T -> o tamponun üreticileri (çok kenar, OR modeli)
 *      - Dolu tamponu bekleyen T -> o tamponun tüketicileri (çok kenar, OR modeli)
 *    Ardından "hiçbir zaman ilerleyemeyecek" iş parçacığı kümesini sabit
 *    nokta (fixpoint) yöntemiyle bulur: bloke olan her iş parçacığı aday
 *    kabul edilir; serbest bırakabilecek iş parçacıklarından en az biri
 *    aday değilse (yani ilerleyebiliyorsa) aday listeden çıkarılır. Geriye
 *    kalan boş olmayan küme KİLİTLENMİŞ kümedir; kilit kenarları için
 *    döngüsel bekleme (circular wait) zinciri ayrıca yazdırılır.
 *    Ayrıca:
 *      - uzun süre bloke kalan iş parçacıkları raporlanır,
 *      - kaynak çekişmesi (aynı kaynağı bekleyen iş parçacığı sayısı)
 *        istatistiği toplanır.
 *    Kilitlenme iki ardışık turda doğrulanırsa kullanıcıya gösterilir ve
 *    çözüm için bir KURBAN seçilir; kurban tuttuğu kilitleri/elemanı
 *    bırakıp geri çekilir (rollback). Böylece sistem çalışmaya devam eder ve
 *    kilitlenme sıklığı ölçülebilir.
 * --------------------------------------------------------------------------
 */
#ifndef DEADLOCK_H
#define DEADLOCK_H

#include "config.h"

struct Tampon;

typedef enum {
    DURUM_CALISIYOR = 0,   /* bloke değil                                   */
    DURUM_KILIT_BEKLIYOR,  /* bir tamponun mutex'ini bekliyor               */
    DURUM_BOS_BEKLIYOR,    /* tampon boş, eleman gelmesini bekliyor          */
    DURUM_DOLU_BEKLIYOR,   /* tampon dolu, yer açılmasını bekliyor           */
    DURUM_BITTI            /* iş parçacığı sonlandı                          */
} BeklemeDurumu;

/* ---- Kaynak takip tablosu ---- */
void kt_baslat(const Yapilandirma *y, struct Tampon *tamponlar);
void kt_kilit_bekliyor(int ip, int kaynak);
void kt_kilit_vazgecti(int ip);
void kt_kilit_alindi(int ip, int kaynak);
void kt_kilit_birakildi(int ip, int kaynak);
/* kilit_birakiliyor: bekleme sırasında mutex bırakılıyorsa 1 (cond_wait) */
void kt_kosul_bekliyor(int ip, int tampon, BeklemeDurumu durum, int kilit_birakiliyor);
void kt_kosul_bitti(int ip, int tampon, int kilit_geri_alindi);
void kt_eleman_tutuyor(int ip, int var_mi);
int  kt_kilit_sahibi(int kaynak);          /* sahibin iş parçacığı indeksi, yoksa -1 */
const char *kt_ip_adi(int ip);             /* indeksten iş parçacığı adı ("-" : yok) */
int  kt_kurban_mi(int ip);
void kt_kurban_temizle(int ip);
void kt_bitti(int ip);

/* ---- Dedektör ---- */
int  dedektor_baslat(int periyot_ms);
void dedektor_durdur(void);

typedef struct {
    long kilitlenme_sayisi;    /* tespit edilip kurbanla çözülen kilitlenmeler   */
    long cozulemeyen;          /* kurban seçilemeyen kalıcı bloke durumları      */
    long uzun_bloke_uyarisi;   /* eşikten uzun bloke kalma uyarıları             */
    long analiz_sayisi;        /* dedektörün çalıştığı tur sayısı                */
} DedektorOzeti;
void dedektor_ozeti(DedektorOzeti *o);

/* Bir tampon için kaynak çekişmesi: dedektör turlarında aynı tamponu
 * (kilidini veya koşulunu) bekleyen iş parçacığı sayısının ortalaması ve
 * en büyük değeri. */
void kt_cekisme(int tampon, double *ortalama_bekleyen, int *maks_bekleyen);

#endif /* DEADLOCK_H */
