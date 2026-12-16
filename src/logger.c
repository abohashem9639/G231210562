/*
 * logger.c
 * --------------------------------------------------------------------------
 * logger.h içinde tanımlanan iş parçacığı güvenli loglama modülü.
 * --------------------------------------------------------------------------
 */
#include "logger.h"
#include "common/utils.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>

static pthread_mutex_t log_kilidi = PTHREAD_MUTEX_INITIALIZER;
static FILE *log_dosyasi = NULL;
static int ekran_sev = LOG_OLAY;
static int dosya_sev = LOG_KILIT;

int log_baslat(const char *dosya_yolu, int ekran_seviyesi, int dosya_seviyesi)
{
    ekran_sev = ekran_seviyesi;
    dosya_sev = dosya_seviyesi;
    if (dosya_yolu) {
        log_dosyasi = fopen(dosya_yolu, "w");
        if (!log_dosyasi)
            return -1;
        /* Büyük tampon: çok sayıda küçük yazma işlemini birleştirerek
         * loglamanın sistem performansını bozmasını azaltır. */
        setvbuf(log_dosyasi, NULL, _IOFBF, 1 << 20);
    }
    return 0;
}

int log_aktif(int seviye)
{
    return seviye <= ekran_sev || (log_dosyasi && seviye <= dosya_sev);
}

void log_yaz(int seviye, const char *bicim, ...)
{
    if (!log_aktif(seviye))
        return;

    /* Metni kilit DIŞINDA hazırlarız; kritik bölgeyi kısa tutmak için. */
    char satir[1024];
    va_list ap;
    va_start(ap, bicim);
    vsnprintf(satir, sizeof satir, bicim, ap);
    va_end(ap);

    /* ---- Kritik bölge: yalnızca bir iş parçacığı aynı anda yazar ---- */
    pthread_mutex_lock(&log_kilidi);
    /* Zaman damgası kilit İÇİNDE alınır; böylece dosyadaki satırlar zaman
     * sırasıyla tutarlı olur. */
    double t = simdi_ms();
    if (seviye <= ekran_sev)
        printf("[%9.3f ms] %s\n", t, satir);
    if (log_dosyasi && seviye <= dosya_sev)
        fprintf(log_dosyasi, "[%9.3f ms] %s\n", t, satir);
    pthread_mutex_unlock(&log_kilidi);
}

void log_kapat(void)
{
    pthread_mutex_lock(&log_kilidi);
    fflush(stdout);
    if (log_dosyasi) {
        fclose(log_dosyasi);
        log_dosyasi = NULL;
    }
    pthread_mutex_unlock(&log_kilidi);
}
