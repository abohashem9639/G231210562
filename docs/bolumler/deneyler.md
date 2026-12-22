# 5. Deneyler

## 5.1 Deney ortamı ve yöntem

Deneyler Linux (x86-64, 2 çekirdek) üzerinde, projenin Makefile'ındaki "make deneyler" hedefiyle çalıştırılmıştır. Bu hedef programı önce örnek yapılandırmayla kısa süre ayrıntılı modda çalıştırır (üretim, tüketim ve kilit alma/bırakma olaylarının terminal çıktısında görünmesi için), ardından beş deneyi sırayla 60'ar saniye çalıştırır. Her deneyin terminal çıktısı "sonuclar" klasörüne ayrı bir metin dosyası olarak, özet metrikleri ise karşılaştırma için tek bir CSV dosyasına satır olarak kaydedilmiştir.

Tüm deneylerde iş parçacıklarının periyotları milisaniye cinsindendir. Üretici, periyodu kadar uyuyup bir eleman üretir; tüketici bir eleman alıp hesaplamayı simüle etmek için periyodu kadar uyur. Bu yüzden 10 ms periyotlu bir üretici en fazla saniyede 100, 50 ms periyotlu bir üretici en fazla saniyede 20 eleman üretebilir. Tablolardaki "teorik üst sınır" değerleri bu hesapla bulunmuştur.

Ölçülen metrikler: **verim** (tamponlardan alınan toplam elemanın süreye bölümü; ara iş parçacıklı deneylerde her aşamadaki tüketim ayrı sayılır), **ortalama kilit bekleme süresi** (tampon kilidini almak için geçen süre), **ortalama bloke süresi** (tampon dolu/boş olduğu için koşul değişkeninde geçen, olay başına süre), **bloke oranı** (çalışma süresinin bloke geçen yüzdesi, tüm iş parçacıklarının ortalaması), **CPU kullanımı** (tek çekirdek = %100) ve **kilitlenme sıklığı** (dakika başına tespit edilen kilitlenme).

## 5.2 Deney yapılandırmaları

| Deney | Üreticiler | Tüketiciler | Tampon | Teorik sınır |
|-------------|-----------------|------------------------------|---------|-----------|
| 1 – Düşük yük | 2 × 10 ms → A | 2 × 10 ms ← A | A[6] | 200/sn |
| 2 – Yüksek yük | 10 × 10 ms → A | 10 × 10 ms ← A | A[20] | 1000/sn |
| 3 – Kilitlenme | 2 × 10 ms → A, 2 × 10 ms → B | 2 × A+B, 2 × B+A (kilitler zıt sırada, iç içe), 1 × yalnızca A | A[5], B[5] | – |
| 4 – Darboğaz | 4 × 50 ms → A | 10 × 10 ms ← A | A[5] | 80/sn |
| 5 – Döngüsel | 2 × 100 ms → A | 2 × A→B, 6 × B→A, 2 × yalnızca A (10 ms) | A[5], B[5] | – |

## 5.3 Sonuçlar

| Metrik | Deney 1 | Deney 2 | Deney 3 | Deney 4 | Deney 5 |
|--------------------------------|---------|---------|---------|---------|---------|
| İş parçacığı sayısı | 4 | 20 | 9 | 14 | 12 |
| Toplam üretim (eleman) | 11 832 | 59 200 | 381 | 4 784 | 3 594 |
| Toplam tüketim (eleman) | 11 832 | 59 199 | 375 | 4 784 | 3 592 |
| Verim (eleman/sn) | 197,02 | 985,93 | 6,24 | 79,67 | 59,77 |
| Ort. kilit bekleme (ms) | 0,0043 | 0,0186 | 299,28 | 0,0113 | 0,0062 |
| Ort. bloke süresi (ms/olay) | 0,112 | 0,106 | 471,23 | 115,12 | 156,53 |
| Ort. eleman tamponda bekleme (ms) | 0,588 | 0,564 | 934,91 | 0,067 | 0,069 |
| Bloke oranı (%) | 0,06 | 0,05 | 16,73 | 65,65 | 78,14 |
| CPU kullanımı (%) | 1,44 | 4,30 | 1,10 | 1,00 | 1,07 |
| Kilitlenme sayısı | 0 | 0 | 299 | 0 | 0 |
| Kilitlenme sıklığı (1/dk) | 0 | 0 | 298,6 | 0 | 0 |
| Çözülemeyen kilitlenme | 0 | 0 | 0 | 0 | 0 |

Deneylerin süresi 60,04–60,10 sn arasında ölçülmüştür; küçük fark, süre dolduktan sonra iş parçacıklarının uykudan uyanıp sonlanmasının beklenmesinden kaynaklanır. Deney 2, 3 ve 5'te üretim ile tüketim arasındaki küçük farklar (1, 6 ve 2 eleman) kayıp değildir: bunlar süre dolduğunda tamponlarda kalan ve henüz alınmamış elemanlardır. Hiçbir deneyde eleman kaybolmamış veya iki kez tüketilmemiştir.

Deney 3'te dedektör ilk kilitlenmeyi programın 200. milisaniyesinde tespit etmiştir. Bu ilk raporda bekleme grafiğinde C1'in B kilidi için C2'yi, C2'nin de A kilidi için C1'i beklediği döngü, A kilidini bekleyen 5 ve B kilidini bekleyen 4 iş parçacığı (kaynak çekişmesi) gösterilmiş ve C2 kurban seçilmiştir. Deney süresince 299 kilitlenmenin her biri aynı biçimde raporlanıp çözülmüş, çözülemeyen kilitlenme veya atılan eleman olmamıştır. Darboğaz deneyinde tüketicilerin her biri zamanının %90–93'ünü, döngüsel deneyde ara iş parçacıkları %89–99'unu boş tampon beklerken geçirmiştir. Bu sonuçların yorumu bir sonraki bölümde yapılmaktadır.
