/*
 * utils.c
 * --------------------------------------------------------------------------
 * utils.h içinde tanımlanan yardımcı fonksiyonların gerçekleştirimi.
 * --------------------------------------------------------------------------
 */
#include "utils.h"

#include <errno.h>
#include <pthread.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/resource.h>
#include <unistd.h>
#endif

/* Genel çalışma bayrağı: başlangıçta 1 (çalışıyor). */
atomic_int sistem_calisiyor = 1;

/* Zaman ölçümünün sıfır noktası (monoton saate göre). */
static struct timespec baslangic;

/* timespec değerini nanosaniyeye çevirir. */
static uint64_t ts_ns(const struct timespec *ts)
{
    return (uint64_t)ts->tv_sec * 1000000000ULL + (uint64_t)ts->tv_nsec;
}

void zaman_baslat(void)
{
    /* CLOCK_MONOTONIC: sistem saati değiştirilse bile geriye gitmez,
     * bu yüzden süre ölçümü için doğru seçimdir. */
    clock_gettime(CLOCK_MONOTONIC, &baslangic);
}

uint64_t simdi_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return ts_ns(&t) - ts_ns(&baslangic);
}

double simdi_ms(void)
{
    return (double)simdi_ns() / 1e6;
}

void uyku_us(int us)
{
    if (us <= 0)
        return;
    struct timespec istek, kalan;
    istek.tv_sec = us / 1000000;
    istek.tv_nsec = (long)(us % 1000000) * 1000L;
    /* nanosleep bir sinyal tarafından kesilirse (EINTR) kalan süre kadar
     * uyumaya devam ederiz; böylece uyku süresi kısalmaz. */
    while (nanosleep(&istek, &kalan) == -1 && errno == EINTR)
        istek = kalan;
}

void uyku_ms(int ms)
{
    uyku_us(ms * 1000);
}

void bitis_zamani_hesapla(struct timespec *ts, int ms)
{
    /* pthread zaman aşımlı fonksiyonları varsayılan olarak CLOCK_REALTIME
     * saatine göre mutlak zaman bekler. */
    clock_gettime(CLOCK_REALTIME, ts);
    ts->tv_sec += ms / 1000;
    ts->tv_nsec += (long)(ms % 1000) * 1000000L;
    if (ts->tv_nsec >= 1000000000L) { /* nanosaniye taşmasını düzelt */
        ts->tv_sec += 1;
        ts->tv_nsec -= 1000000000L;
    }
}

uint32_t rastgele(uint32_t *durum)
{
    /* xorshift32: küçük, hızlı ve iş parçacığına özel durum kullanır. */
    uint32_t x = *durum ? *durum : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *durum = x;
    return x;
}

double cpu_suresi_sn(void)
{
#ifdef _WIN32
    FILETIME olusma, bitis, cekirdek, kullanici;
    if (!GetProcessTimes(GetCurrentProcess(), &olusma, &bitis, &cekirdek, &kullanici))
        return 0.0;
    ULARGE_INTEGER c, k;
    c.LowPart = cekirdek.dwLowDateTime;   c.HighPart = cekirdek.dwHighDateTime;
    k.LowPart = kullanici.dwLowDateTime;  k.HighPart = kullanici.dwHighDateTime;
    return (double)(c.QuadPart + k.QuadPart) / 1e7; /* 100 ns birimden saniyeye */
#else
    struct rusage r;
    getrusage(RUSAGE_SELF, &r);
    return (double)r.ru_utime.tv_sec + r.ru_utime.tv_usec / 1e6 +
           (double)r.ru_stime.tv_sec + r.ru_stime.tv_usec / 1e6;
#endif
}

long cekirdek_sayisi(void)
{
#ifdef _WIN32
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    return (long)si.dwNumberOfProcessors;
#else
    return sysconf(_SC_NPROCESSORS_ONLN);
#endif
}

#ifdef _WIN32
/* Windows'ta varsayılan zamanlayıcı çözünürlüğü ~15.6 ms'dir; 10 ms'lik
 * uykuların doğru çalışması için 1 ms çözünürlük istenir. */
typedef unsigned int (__stdcall *TimePeriodFn)(unsigned int);
static TimePeriodFn zaman_al_fn(const char *ad)
{
    HMODULE m = LoadLibraryA("winmm.dll");
    return m ? (TimePeriodFn)(void *)GetProcAddress(m, ad) : NULL;
}
void zamanlayici_hazirla(void)
{
    SetConsoleOutputCP(CP_UTF8); /* Türkçe karakterler konsolda doğru görünsün */
    TimePeriodFn f = zaman_al_fn("timeBeginPeriod");
    if (f) f(1);
}
void zamanlayici_birak(void)
{
    TimePeriodFn f = zaman_al_fn("timeEndPeriod");
    if (f) f(1);
}
#else
/* Linux'ta özel bir hazırlığa gerek yoktur. */
void zamanlayici_hazirla(void) {}
void zamanlayici_birak(void) {}
#endif
