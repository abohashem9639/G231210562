/*
 * consumer.c
 * --------------------------------------------------------------------------
 * Tüketici (ve ara) iş parçacığı.
 *
 * Döngü:
 *   1. girdi tampon(lar)ından eleman al (boşsa bekle). Tek girdi varsa
 *      tampon_cikar, birden fazla girdi varsa (A+B>C) kilitleri iç içe
 *      alan tampon_coklu_cikar kullanılır.
 *   2. periyot_ms kadar uyu (hesaplama/işleme simülasyonu)
 *   3. çıktı tamponu tanımlıysa (ara iş parçacığı, örn. B>C3>A) işlenmiş
 *      değeri çıktı tampon(lar)ına ekle (doluysa bekle).
 *
 * Ara iş parçacığı elinde eleman tutarken çıktı tamponu doluysa bekler;
 * bu durum dedektöre "eleman tutuyor" olarak bildirilir, böylece dedektör
 * döngüsel bağımlılıkta (A->B->A) bu iş parçacığını kurban seçebilir.
 * --------------------------------------------------------------------------
 */
#include "is_parcacigi.h"
#include "buffer.h"
#include "deadlock.h"
#include "logger.h"
#include "common/utils.h"

/* Alınan elemanları "işler": değerlerin toplamına 1 ekler (işlenme
 * aşamasını temsil eder) ve taşmayı önlemek için sınırlar. */
static int isle(const Eleman *e, int n)
{
    long long toplam = 0;
    for (int k = 0; k < n; k++) toplam += e[k].deger;
    return (int)((toplam + 1) % 1000000000LL);
}

void *tuketici_calis(void *arg)
{
    IsParcacigi *ip = (IsParcacigi *)arg;
    const IsParcacigiAyari *a = ip->ayar;

    log_yaz(LOG_OLAY, "%s başladı (%s, periyot %d ms)", a->ad,
            a->cikti_sayisi ? "ara iş parçacığı" : "tüketici", a->periyot_ms);

    while (atomic_load(&sistem_calisiyor)) {
        /* ---- 1) Tüketim ---- */
        Eleman e[MAKS_BAGLANTI];
        TamponSonuc r = (a->girdi_sayisi == 1)
            ? tampon_cikar(ip->girdiler[0], &e[0], ip)
            : tampon_coklu_cikar(ip->girdiler, a->girdi_sayisi, e, ip);

        if (r == TAMPON_DURDU) break;
        if (r == TAMPON_IPTAL) {            /* kurban: kilitleri zaten bıraktı */
            kurban_islemini_bitir(ip);
            continue;
        }

        /* ---- 2) İşleme simülasyonu ---- */
        if (a->cikti_sayisi) kt_eleman_tutuyor(ip->indeks, 1);
        uyku_ms(a->periyot_ms);

        /* ---- 3) Ara iş parçacığı ise sonucu üret ---- */
        if (a->cikti_sayisi) {
            int deger = isle(e, a->girdi_sayisi);
            int dur = 0;
            for (int k = 0; k < a->cikti_sayisi; k++) {
                r = tampon_ekle(ip->ciktilar[k], deger, ip);
                if (r == TAMPON_DURDU) { dur = 1; break; }
                if (r == TAMPON_IPTAL) {
                    /* Döngüsel bağımlılığı kırmak için elimizdeki eleman atılır. */
                    ip->metrik.atilan++;
                    log_yaz(LOG_OZET, "%s elindeki %d değerini attı (kilitlenme çözümü)", a->ad, deger);
                    kt_eleman_tutuyor(ip->indeks, 0);
                    kurban_islemini_bitir(ip);
                    break;
                }
            }
            kt_eleman_tutuyor(ip->indeks, 0);
            if (dur) break;
        }
    }

    kt_bitti(ip->indeks);
    log_yaz(LOG_OLAY, "%s sonlandı", a->ad);
    return NULL;
}
