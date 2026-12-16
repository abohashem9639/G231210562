/*
 * logger.h
 * --------------------------------------------------------------------------
 * İş parçacığı güvenli (thread-safe) loglama modülü.
 *
 * Her log satırı, programın başlangıcından itibaren geçen süreyle
 * (milisaniye) birlikte yazılır. Loglar iki hedefe gider:
 *   - log dosyası  : dosya_seviyesi ve altındaki TÜM olaylar
 *   - ekran (stdout): ekran_seviyesi ve altındaki olaylar
 *
 * Seviyeler (küçük sayı = daha önemli):
 *   LOG_OZET  (0) : başlangıç/bitiş, kilitlenme tespiti, durum özetleri
 *   LOG_OLAY  (1) : üretim / tüketim olayları, uzun bloke uyarıları
 *   LOG_KILIT (2) : kilit alma / bırakma, koşul değişkeni beklemeleri
 *   LOG_DETAY (3) : kaynak çekişmesi örnekleri gibi ayrıntılar
 *
 * Log yazımı kendi mutex'i ile korunur; böylece farklı iş parçacıklarının
 * satırları birbirine karışmaz.
 * --------------------------------------------------------------------------
 */
#ifndef LOGGER_H
#define LOGGER_H

enum {
    LOG_OZET = 0,
    LOG_OLAY = 1,
    LOG_KILIT = 2,
    LOG_DETAY = 3
};

/* Logger'ı başlatır. dosya_yolu NULL ise dosyaya yazılmaz.
 * Başarılıysa 0, dosya açılamazsa -1 döner. */
int log_baslat(const char *dosya_yolu, int ekran_seviyesi, int dosya_seviyesi);

/* printf biçiminde log yazar. Satır sonu otomatik eklenir. */
void log_yaz(int seviye, const char *bicim, ...)
    __attribute__((format(printf, 2, 3)));

/* Verilen seviyenin herhangi bir hedefe yazılıp yazılmayacağını söyler.
 * Pahalı log metni hazırlamadan önce kontrol için kullanılır. */
int log_aktif(int seviye);

/* Dosyayı kapatır. */
void log_kapat(void);

#endif /* LOGGER_H */
