/*
 * config.c
 * --------------------------------------------------------------------------
 * Yapılandırma dosyası ayrıştırıcısının gerçekleştirimi (biçim için
 * config.h dosyasına bakınız).
 *
 * Dosya üç geçişte işlenir:
 *   1. geçiş: tampon tanımları  (A[22])  ve süre (t:20)
 *   2. geçiş: bağlantılar        (P1>A, A>C1, B>C3>A, A+B>C4)
 *   3. geçiş: zamanlamalar       (P1:2)
 * Böylece satırların dosyadaki sırası önemli olmaz.
 * --------------------------------------------------------------------------
 */
#include "config.h"
#include "logger.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAKS_SATIR_UZUNLUGU 256
#define VARSAYILAN_SURE_SN  20
#define VARSAYILAN_PERIYOT_MS 10  /* zamanlaması yazılmamış iş parçacıkları için */

/* ------------------------------------------------------------------ */
/* Yardımcı fonksiyonlar                                               */
/* ------------------------------------------------------------------ */

/* Satırdaki yorumları ("//" ve "#") ve tüm boşluk karakterlerini siler.
 * Örn: "  B>C3>A //açıklama\r\n"  ->  "B>C3>A" */
static void satiri_temizle(char *s)
{
    char *yorum = strstr(s, "//");
    if (yorum) *yorum = '\0';
    yorum = strchr(s, '#');
    if (yorum) *yorum = '\0';

    char *yaz = s;
    for (char *oku = s; *oku; oku++) {
        unsigned char c = (unsigned char)*oku;
        if (c == 0xEF || c == 0xBB || c == 0xBF) continue; /* UTF-8 BOM */
        if (!isspace(c)) *yaz++ = (char)c;
    }
    *yaz = '\0';
}

/* Ad geçerli mi? (harf, rakam veya '_' ; boş olamaz ; uzunluk sınırlı) */
static int ad_gecerli_mi(const char *ad)
{
    size_t n = strlen(ad);
    if (n == 0 || n >= AD_UZUNLUGU) return 0;
    for (size_t i = 0; i < n; i++)
        if (!isalnum((unsigned char)ad[i]) && ad[i] != '_') return 0;
    return 1;
}

/* Metnin tamamı pozitif tamsayı mı? Öyleyse değeri *deger içine yazar. */
static int tamsayi_oku(const char *s, int *deger)
{
    if (!*s) return 0;
    char *son;
    long v = strtol(s, &son, 10);
    if (*son != '\0' || v <= 0 || v > 1000000) return 0;
    *deger = (int)v;
    return 1;
}

/* Ada göre tampon indeksini bulur; yoksa -1. */
static int tampon_bul(const Yapilandirma *y, const char *ad)
{
    for (int i = 0; i < y->tampon_sayisi; i++)
        if (strcmp(y->tamponlar[i].ad, ad) == 0) return i;
    return -1;
}

/* Ada göre iş parçacığı indeksini bulur; yoksa -1. */
static int ip_bul(const Yapilandirma *y, const char *ad)
{
    for (int i = 0; i < y->is_parcacigi_sayisi; i++)
        if (strcmp(y->is_parcaciklari[i].ad, ad) == 0) return i;
    return -1;
}

/* İş parçacığını bulur; yoksa yeni bir kayıt oluşturur. Hata: -1. */
static int ip_bul_veya_ekle(Yapilandirma *y, const char *ad)
{
    int i = ip_bul(y, ad);
    if (i >= 0) return i;
    if (y->is_parcacigi_sayisi >= MAKS_IS_PARCACIGI) return -1;
    i = y->is_parcacigi_sayisi++;
    memset(&y->is_parcaciklari[i], 0, sizeof y->is_parcaciklari[i]);
    strcpy(y->is_parcaciklari[i].ad, ad);
    return i;
}

/* "A+B" biçimindeki tampon listesini indeks dizisine çevirir.
 * Başarılıysa eleman sayısını, hata varsa -1 döndürür.
 * Tüm adlar tanımlı tampon değilse 0 döner (ad bir iş parçacığı olabilir). */
static int tampon_listesi_coz(const Yapilandirma *y, const char *metin,
                              int *indeksler, int maks)
{
    char kopya[MAKS_SATIR_UZUNLUGU];
    snprintf(kopya, sizeof kopya, "%s", metin);
    int adet = 0;
    char *kayit = NULL;
    for (char *parca = strtok_r(kopya, "+", &kayit); parca;
         parca = strtok_r(NULL, "+", &kayit)) {
        int t = tampon_bul(y, parca);
        if (t < 0) return 0;             /* tampon değil */
        if (adet >= maks) return -1;     /* çok fazla tampon */
        for (int k = 0; k < adet; k++)   /* aynı tampon iki kez yazılmış */
            if (indeksler[k] == t) return -1;
        indeksler[adet++] = t;
    }
    return adet;
}

/* ------------------------------------------------------------------ */
/* Satır işleyiciler                                                   */
/* ------------------------------------------------------------------ */

/* 1. geçiş: "A[22]" veya "t:20". Diğer satırlar atlanır. */
static int gecis1_isle(Yapilandirma *y, char *s, int satir_no, int *sure_var)
{
    char *ac = strchr(s, '[');
    if (ac) {
        char *kapa = strchr(ac, ']');
        if (!kapa || kapa[1] != '\0') {
            fprintf(stderr, "Satir %d: tampon tanimi hatali: %s\n", satir_no, s);
            return -1;
        }
        *ac = '\0';
        *kapa = '\0';
        int kapasite;
        if (!ad_gecerli_mi(s) || !tamsayi_oku(ac + 1, &kapasite)) {
            fprintf(stderr, "Satir %d: gecersiz tampon adi/boyutu\n", satir_no);
            return -1;
        }
        if (tampon_bul(y, s) >= 0) {
            fprintf(stderr, "Satir %d: '%s' tamponu iki kez tanimlanmis\n", satir_no, s);
            return -1;
        }
        if (y->tampon_sayisi >= MAKS_TAMPON) {
            fprintf(stderr, "Satir %d: en fazla %d tampon tanimlanabilir\n", satir_no, MAKS_TAMPON);
            return -1;
        }
        TamponAyari *t = &y->tamponlar[y->tampon_sayisi++];
        strcpy(t->ad, s);
        t->kapasite = kapasite;
        return 0;
    }
    if (s[0] == 't' && s[1] == ':') {
        if (!tamsayi_oku(s + 2, &y->sure_sn)) {
            fprintf(stderr, "Satir %d: gecersiz sure: %s\n", satir_no, s);
            return -1;
        }
        *sure_var = 1;
    }
    return 0;
}

/* 2. geçiş: bağlantı satırları ("X>Y" veya "X>Y>Z"). */
static int gecis2_isle(Yapilandirma *y, char *s, int satir_no)
{
    if (!strchr(s, '>')) return 0;

    /* '>' ile parçalara ayır */
    char *parcalar[4];
    int n = 0;
    char *kayit = NULL;
    for (char *p = strtok_r(s, ">", &kayit); p; p = strtok_r(NULL, ">", &kayit)) {
        if (n >= 4) break;
        parcalar[n++] = p;
    }
    if (n < 2 || n > 3) {
        fprintf(stderr, "Satir %d: baglanti 'X>Y' veya 'X>Y>Z' biciminde olmali\n", satir_no);
        return -1;
    }

    int girdiler[MAKS_BAGLANTI], ciktilar[MAKS_BAGLANTI];
    int g_say = 0, c_say = 0;
    const char *ip_adi;

    if (n == 3) {
        /* GIRDI > IS_PARCACIGI > CIKTI */
        g_say = tampon_listesi_coz(y, parcalar[0], girdiler, MAKS_BAGLANTI);
        c_say = tampon_listesi_coz(y, parcalar[2], ciktilar, MAKS_BAGLANTI);
        ip_adi = parcalar[1];
        if (g_say <= 0 || c_say <= 0) {
            fprintf(stderr, "Satir %d: '%s' veya '%s' tanimli bir tampon degil\n",
                    satir_no, parcalar[0], parcalar[2]);
            return -1;
        }
    } else {
        g_say = tampon_listesi_coz(y, parcalar[0], girdiler, MAKS_BAGLANTI);
        if (g_say > 0) {
            /* TAMPON > TUKETICI */
            ip_adi = parcalar[1];
        } else {
            /* URETICI > TAMPON */
            g_say = 0;
            ip_adi = parcalar[0];
            c_say = tampon_listesi_coz(y, parcalar[1], ciktilar, MAKS_BAGLANTI);
            if (c_say <= 0) {
                fprintf(stderr, "Satir %d: '%s' tanimli bir tampon degil\n", satir_no, parcalar[1]);
                return -1;
            }
        }
    }

    if (!ad_gecerli_mi(ip_adi) || tampon_bul(y, ip_adi) >= 0) {
        fprintf(stderr, "Satir %d: gecersiz is parcacigi adi '%s'\n", satir_no, ip_adi);
        return -1;
    }
    int i = ip_bul_veya_ekle(y, ip_adi);
    if (i < 0) {
        fprintf(stderr, "Satir %d: en fazla %d is parcacigi olabilir\n", satir_no, MAKS_IS_PARCACIGI);
        return -1;
    }
    IsParcacigiAyari *ip = &y->is_parcaciklari[i];
    if (ip->girdi_sayisi + g_say > MAKS_BAGLANTI || ip->cikti_sayisi + c_say > MAKS_BAGLANTI) {
        fprintf(stderr, "Satir %d: '%s' icin cok fazla baglanti\n", satir_no, ip_adi);
        return -1;
    }
    for (int k = 0; k < g_say; k++) ip->girdiler[ip->girdi_sayisi++] = girdiler[k];
    for (int k = 0; k < c_say; k++) ip->ciktilar[ip->cikti_sayisi++] = ciktilar[k];
    return 0;
}

/* 3. geçiş: zamanlama satırları ("P1:2"). */
static int gecis3_isle(Yapilandirma *y, char *s, int satir_no)
{
    char *iki_nokta = strchr(s, ':');
    if (!iki_nokta || strchr(s, '>') || strchr(s, '[')) return 0;
    if (s[0] == 't' && iki_nokta == s + 1) return 0; /* süre satırı */

    *iki_nokta = '\0';
    int i = ip_bul(y, s);
    if (i < 0) {
        fprintf(stderr, "Satir %d: '%s' icin baglanti tanimlanmamis\n", satir_no, s);
        return -1;
    }
    if (!tamsayi_oku(iki_nokta + 1, &y->is_parcaciklari[i].periyot_ms)) {
        fprintf(stderr, "Satir %d: gecersiz periyot: %s\n", satir_no, iki_nokta + 1);
        return -1;
    }
    return 0;
}

/* Okunan yapılandırmanın tutarlılığını denetler; eksik periyotları
 * varsayılan değerle tamamlar. */
static int dogrula(Yapilandirma *y)
{
    if (y->tampon_sayisi == 0 || y->is_parcacigi_sayisi == 0) {
        fprintf(stderr, "Yapilandirmada en az bir tampon ve bir is parcacigi olmali\n");
        return -1;
    }
    for (int i = 0; i < y->is_parcacigi_sayisi; i++) {
        /* Proje dokümanındaki örnekte C3'ün zamanlaması yazılmamıştır; bu
         * yüzden eksik zamanlama hata değil, uyarı olarak ele alınır. */
        if (y->is_parcaciklari[i].periyot_ms <= 0) {
            y->is_parcaciklari[i].periyot_ms = VARSAYILAN_PERIYOT_MS;
            fprintf(stderr, "UYARI: '%s' icin zamanlama tanimlanmamis, %d ms kullanilacak\n",
                    y->is_parcaciklari[i].ad, VARSAYILAN_PERIYOT_MS);
        }
    }
    if (y->is_parcacigi_sayisi < 3)
        fprintf(stderr, "UYARI: proje yapilandirmada en az 3 is parcacigi bekliyor\n");

    /* Üreticisi veya tüketicisi olmayan tamponlar kalıcı bekleme yaratır. */
    for (int t = 0; t < y->tampon_sayisi; t++) {
        int ureten = 0, tuketen = 0;
        for (int i = 0; i < y->is_parcacigi_sayisi; i++) {
            const IsParcacigiAyari *ip = &y->is_parcaciklari[i];
            for (int k = 0; k < ip->cikti_sayisi; k++) ureten += ip->ciktilar[k] == t;
            for (int k = 0; k < ip->girdi_sayisi; k++) tuketen += ip->girdiler[k] == t;
        }
        if (tuketen && !ureten)
            fprintf(stderr, "UYARI: '%s' tamponunu ureten yok; tuketicileri hep bekleyecek\n",
                    y->tamponlar[t].ad);
        if (ureten && !tuketen)
            fprintf(stderr, "UYARI: '%s' tamponunu tuketen yok; dolunca ureticiler bekleyecek\n",
                    y->tamponlar[t].ad);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Dışa açık fonksiyonlar                                              */
/* ------------------------------------------------------------------ */

int yapilandirma_oku(const char *dosya_yolu, Yapilandirma *y)
{
    memset(y, 0, sizeof *y);
    FILE *f = fopen(dosya_yolu, "r");
    if (!f) {
        fprintf(stderr, "Yapilandirma dosyasi acilamadi: %s\n", dosya_yolu);
        return -1;
    }

    char satir[MAKS_SATIR_UZUNLUGU];
    int sure_var = 0;
    int sonuc = 0;

    for (int gecis = 1; gecis <= 3 && sonuc == 0; gecis++) {
        rewind(f);
        int satir_no = 0;
        while (sonuc == 0 && fgets(satir, sizeof satir, f)) {
            satir_no++;
            satiri_temizle(satir);
            if (satir[0] == '\0') continue; /* boş/yorum satırı */
            if (gecis == 1)      sonuc = gecis1_isle(y, satir, satir_no, &sure_var);
            else if (gecis == 2) sonuc = gecis2_isle(y, satir, satir_no);
            else                 sonuc = gecis3_isle(y, satir, satir_no);
        }
    }
    fclose(f);
    if (sonuc != 0) return -1;

    if (!sure_var) {
        fprintf(stderr, "UYARI: sure (t:) tanimlanmamis, %d sn kullanilacak\n", VARSAYILAN_SURE_SN);
        y->sure_sn = VARSAYILAN_SURE_SN;
    }
    return dogrula(y);
}

/* Tampon indeks listesini "A+B" biçiminde metne çevirir. */
static void liste_yaz(const Yapilandirma *y, const int *l, int n, char *cikis, size_t boyut)
{
    cikis[0] = '\0';
    for (int k = 0; k < n; k++) {
        if (k) strncat(cikis, "+", boyut - strlen(cikis) - 1);
        strncat(cikis, y->tamponlar[l[k]].ad, boyut - strlen(cikis) - 1);
    }
}

void yapilandirma_yazdir(const Yapilandirma *y)
{
    log_yaz(LOG_OZET, "=== Yapilandirma ===  sure: %d sn", y->sure_sn);
    for (int t = 0; t < y->tampon_sayisi; t++)
        log_yaz(LOG_OZET, "  Tampon %-4s kapasite=%d", y->tamponlar[t].ad, y->tamponlar[t].kapasite);
    for (int i = 0; i < y->is_parcacigi_sayisi; i++) {
        const IsParcacigiAyari *ip = &y->is_parcaciklari[i];
        char g[64], c[64];
        liste_yaz(y, ip->girdiler, ip->girdi_sayisi, g, sizeof g);
        liste_yaz(y, ip->ciktilar, ip->cikti_sayisi, c, sizeof c);
        const char *tur = ip->girdi_sayisi == 0 ? "uretici"
                        : ip->cikti_sayisi == 0 ? "tuketici" : "ara (tuket+uret)";
        log_yaz(LOG_OZET, "  %-4s %-17s girdi=%-5s cikti=%-5s periyot=%d ms",
                ip->ad, tur, g[0] ? g : "-", c[0] ? c : "-", ip->periyot_ms);
    }
}
