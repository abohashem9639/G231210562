/*
 * producer.c
 * --------------------------------------------------------------------------
 * Üretici iş parçacığı.
 *
 * Döngü:
 *   1. periyot_ms kadar uyu (üretim aralığı)
 *   2. bir tamsayı üret
 *   3. tanımlı her çıktı tamponuna ekle (tampon doluysa yer açılana kadar
 *      bekler - bkz. tampon_ekle)
 *
 * Üretilen değer, hangi üreticiden geldiği loglarda kolayca okunabilsin diye
 *   (iş parçacığı no + 1) * 1.000.000 + sıra no
 * biçimindedir. Örn. P1'in 25. elemanı: 1000025.
 * --------------------------------------------------------------------------
 */
#include "is_parcacigi.h"
#include "buffer.h"
#include "deadlock.h"
#include "logger.h"
#include "common/utils.h"

void geri_cekil(IsParcacigi *ip)
{
    /* Kilitlenme kurbanı, aynı iş parçacıklarıyla hemen yeniden aynı
     * döngüye girmemek için rastgele bir süre bekler (rastgele geri çekilme). */
    int sure = 1 + (int)(rastgele(&ip->rastgele_durum) % (uint32_t)(2 * ip->ayar->periyot_ms + 1));
    log_yaz(LOG_OLAY, "%s geri çekiliyor (%d ms)", ip->ayar->ad, sure);
    uyku_ms(sure);
}

void kurban_islemini_bitir(IsParcacigi *ip)
{
    ip->metrik.kurban_sayisi++;
    kt_kurban_temizle(ip->indeks);
    geri_cekil(ip);
}

void *uretici_calis(void *arg)
{
    IsParcacigi *ip = (IsParcacigi *)arg;
    const IsParcacigiAyari *a = ip->ayar;
    long sira = 0;

    log_yaz(LOG_OLAY, "%s başladı (üretici, periyot %d ms)", a->ad, a->periyot_ms);

    while (atomic_load(&sistem_calisiyor)) {
        uyku_ms(a->periyot_ms);                       /* üretim aralığı */
        if (!atomic_load(&sistem_calisiyor)) break;

        int deger = (ip->indeks + 1) * 1000000 + (int)(++sira % 1000000);

        int dur = 0;
        for (int k = 0; k < a->cikti_sayisi && !dur; k++) {
            TamponSonuc r = tampon_ekle(ip->ciktilar[k], deger, ip);
            if (r == TAMPON_DURDU) {
                dur = 1;
            } else if (r == TAMPON_IPTAL) {
                /* Kurban seçildik: eleman atılır, geri çekilinir. */
                ip->metrik.atilan++;
                kurban_islemini_bitir(ip);
                break;
            }
        }
        if (dur) break;
    }

    kt_bitti(ip->indeks);
    log_yaz(LOG_OLAY, "%s sonlandı", a->ad);
    return NULL;
}
