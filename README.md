# Üretici–Tüketici Sistemi ve Kilitlenme Tespiti

Sakarya Üniversitesi – İşletim Sistemleri 2026–2027 Güz dönem projesi.

GitHub deposu: https://github.com/abohashem9639/G231210562

Paylaşılan sınırlı tamponlar (bounded buffer) üzerinde eşzamanlı çalışan
üretici/tüketici iş parçacıkları, mutex + koşul değişkeni ile senkronizasyon,
Bekleme Grafiği (wait-for graph) tabanlı kilitlenme tespiti ve performans
ölçümü içerir.

## Derleme ve çalıştırma (Linux / WSL)

```bash
make                                   # ./uretici_tuketici oluşturur
./uretici_tuketici configs/ornek.cfg   # örnek yapılandırma
make deneyler                          # 5 deney x 60 sn -> loglar/, sonuclar/
make hizli                             # 5 deney x 5 sn (hızlı kontrol)
make clean
```

Seçenekler:

| Seçenek | Açıklama |
|---|---|
| `-v N` | ekran log seviyesi: 0 özet, 1 +üretim/tüketim (varsayılan), 2 +kilit olayları, 3 +ayrıntı |
| `-d N` | dosya log seviyesi (varsayılan 2) |
| `-l DOSYA` | log dosyası (varsayılan `cikti.log`) |
| `-c DOSYA` | sonuçların satır olarak ekleneceği CSV dosyası |
| `-t SN` | yapılandırmadaki süreyi geçersiz kılar |

## Yapılandırma dosyası

```
A[22]        // A tamponunun kapasitesi
t:20         // çalışma süresi (sn)
P1>A         // P1 üreticisi A'ya üretir
A>C1         // C1 tüketicisi A'dan tüketir
B>C3>A       // C3, B'den tüketir ve A'ya üretir
A+B>C4       // (uzantı) C4, A ve B kilitlerini bu sırayla iç içe alır
P1:2         // P1'in periyodu (ms)
```

`A+B>C` ve `B+A>C` satırları Deney 3'teki "kilitleri ters sırada alma"
senaryosunu kurmak için eklenmiş uzantıdır.

## Dizin yapısı

```
Makefile
README.md
configs/            ornek.cfg, deney1..5.cfg
src/
  main.c            giriş noktası, iş parçacıklarının yaşam döngüsü
  config.c/.h       yapılandırma ayrıştırıcısı
  buffer.c/.h       sınırlı tampon + mutex/koşul değişkeni senkronizasyonu
  producer.c        üretici iş parçacığı
  consumer.c        tüketici / ara iş parçacığı
  deadlock.c/.h     kaynak takip tablosu + kilitlenme dedektörü
  metrics.c/.h      performans raporu ve CSV çıktısı
  logger.c/.h       iş parçacığı güvenli loglama
  is_parcacigi.h    iş parçacığı bağlamı ve metrikleri
  common/utils.c/.h zaman, uyku, rastgele sayı, CPU süresi
docs/REPORT.pdf     teknik rapor
```

## Kilitlenme tespiti (özet)

Dedektör iş parçacığı her 100 ms'de kaynak takip tablosunun anlık görüntüsünü
alır ve bekleme grafiğini kurar:

* kilit bekleyen → kilidin sahibi,
* boş tamponu bekleyen → o tamponun üreticileri,
* dolu tamponu bekleyen → o tamponun tüketicileri.

Serbest kalabilecek hiçbir iş parçacığı olmayan bloke küme sabit nokta
yöntemiyle bulunur. Küme iki ardışık turda aynıysa kilitlenme raporlanır
(kenarlar, döngüsel bekleme zinciri, kaynak çekişmesi), en çok kaynak tutan
iş parçacığı kurban seçilir. Kurban kilitlerini veya elindeki elemanı bırakıp
rastgele bir süre geri çekilir. Böylece sistem çalışmaya devam eder ve
kilitlenme sıklığı ölçülebilir.
