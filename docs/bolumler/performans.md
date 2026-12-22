# 6. Performans Değerlendirmesi

![Deney sonuçları: (a) verim ve teorik üst sınır, (b) ortalama kilit bekleme ve bloke süreleri (logaritmik eksen), (c) bloke kalma oranı, (d) kilitlenme sıklığı](../grafikler/performans_ozet.png){width=100%}

## 6.1 Verim

Düşük ve yüksek yük deneylerinde ölçülen verim teorik üst sınırın %98,5'i (197,0 / 200) ve %98,6'sıdır (985,9 / 1000) (Şekil a). Aradaki küçük fark senkronizasyondan değil zamanlamadan kaynaklanır: her iş parçacığı 10 ms uyuduktan sonra elemanı ekler veya alır; döngünün geri kalanı ve işletim sisteminin uyandırma gecikmesi her periyoda birkaç yüz mikrosaniye ekler. Kilit alma süresi iki deneyde de 0,02 ms'nin altındadır, yani senkronizasyonun verime etkisi ihmal edilebilir düzeydedir.

Darboğaz deneyinde verim (79,7 eleman/sn) üreticilerin toplam hızıyla (4 × 20 = 80 eleman/sn) sınırlıdır. On tüketicinin toplam kapasitesi saniyede 1000 eleman olduğu hâlde bunun yalnızca yaklaşık %8'i kullanılabilmiştir. Bir veri hattında verimi en yavaş aşama belirler: tüketici eklemek verimi değiştirmez, üretici hızını artırmak değiştirir.

Döngüsel bağımlılık deneyinde verim (59,8 eleman/sn) her aşamadaki tüketimi saydığı için üreticilerin hızından (20 eleman/sn) yüksektir. Üretilen her eleman ortalama üç kez tüketilmiştir (3 592 / 1 198 ≈ 3): A'dan B'ye, B'den tekrar A'ya ve son olarak yalnızca A tüketen bir iş parçacığına. Uçtan uca bakıldığında sistemden çıkan eleman sayısı üretilen sayıya eşittir.

Kilitlenme deneyinde verim 6,24 eleman/sn'ye düşmüştür; dört üreticinin toplam hızı saniyede 400 eleman olduğu hâlde sistem bunun %2'sinden azını işleyebilmiştir. Kilitlenmeler çözülse de iş parçacıkları zamanlarının büyük kısmını kilit beklerken geçirmiştir.

## 6.2 Bekleme süreleri ve çekişme

Şekil (b)'de iki bekleme türü ayrı gösterilmiştir. Kilit beklemesi, birden fazla iş parçacığının aynı tampon kilidine aynı anda erişmek istemesinden (çekişme) doğar. Bloke süresi ise tampon dolu ya da boş olduğu için koşul değişkeninde geçen süredir ve sistemin kapasite dengesini yansıtır.

İş parçacığı sayısı 4'ten 20'ye çıkarıldığında ortalama kilit bekleme süresi 0,0043 ms'den 0,0186 ms'ye, yaklaşık 4,3 katına çıkmıştır. Aynı kilit için yarışan iş parçacığı arttıkça kilidi dolu bulma olasılığı da artar; bu çekişmenin beklenen etkisidir. Yine de değer milisaniyenin çok altında kalmıştır, çünkü kritik bölge yalnızca tampon göstergelerinin güncellenmesini kapsar ve uyuma kilit dışında yapılır.

Darboğaz ve döngüsel deneylerde kilit bekleme yine çok düşüktür (0,011 ve 0,006 ms), ancak bloke süresi olay başına 115 ve 157 ms'dir. Buradaki sorun kilit çekişmesi değil, tamponun çoğu zaman boş olmasıdır. Nitekim bu deneylerde bir eleman tampona girdikten ortalama 0,07 ms sonra alınmıştır, çünkü onu bekleyen bir tüketici hep hazırdır. Kilitlenme deneyinde ise kilit bekleme 299 ms, bir elemanın tamponda bekleme süresi yaklaşık 935 ms'dir.

## 6.3 Bloke olma oranı

Bloke oranı tüm iş parçacıklarının ortalamasıdır (Şekil c). Düşük ve yüksek yükte üretim ve tüketim hızları eşit olduğu için iş parçacıkları neredeyse hiç bloke olmamıştır (%0,1'in altında). Darboğaz deneyindeki %65,7, hiç bloke olmayan 4 üretici ile zamanlarının %90–93'ünü bekleyerek geçiren 10 tüketicinin ortalamasıdır. Döngüsel deneyde (%78,1) üreticiler yavaş olduğu için tamponlar çoğunlukla boştur ve 10 tüketicinin tamamı veri bekler. Kilitlenme deneyindeki oranın (%16,7) düşük görünmesinin nedeni, bu deneydeki beklemelerin çoğunun tampon değil kilit beklemesi olmasıdır; kilit beklemesi bu orana dahil değildir ve ayrı ölçülmüştür.

## 6.4 Kilitlenme sıklığı

Yalnızca kilitlerin ters sırada alındığı Deney 3'te kilitlenme oluşmuştur: 60 saniyede 299, yani dakikada yaklaşık 300 (Şekil d). Bu değer rastgele değildir. Dedektör her 100 ms'de bir analiz yapar ve bir kilitlenmeyi ancak iki ardışık turda aynı küme bloke kaldığında raporlar; bu yüzden tespit yaklaşık 200 ms sürer. Kurban geri çekildikten sonra ters sırada kilit alan iş parçacıkları hemen yeniden kilitlenir. Sonuçta sistem her 200 ms'de bir kilitlenmektedir (600 analiz turunda 299 kilitlenme, yaklaşık her iki turda bir). Ölçülen sıklık, kilitlenme olasılığıyla değil dedektörün tepki süresiyle sınırlıdır; periyot kısaltılırsa sıklık artar.

Döngüsel bağımlılık deneyinde A ile B arasında döngüsel veri akışı olmasına rağmen kilitlenme oluşmamıştır. Kilitlenme için iki tamponun aynı anda dolu olması gerekir: A'dan B'ye aktaranlar B'nin, B'den A'ya aktaranlar A'nın boşalmasını bekler. Ancak yalnızca A'yı tüketen C9 ve C10 hiçbir tamponu beklemeden A'yı boşaltmaya devam eder ve bu döngüyü kırar. Ayrıca üreticiler yavaş olduğu için tamponlar çoğunlukla boştur.

## 6.5 CPU kullanımı

CPU kullanımı tüm deneylerde %1–4,3 arasında kalmıştır. Koşul değişkeni beklemesi işlemciyi meşgul etmediği için (meşgul bekleme yoktur) bloke oranı yüksek Deney 4 ve 5'te bile kullanım düşüktür; en yüksek değer, yaklaşık 118 000 kilit alma işleminin yapıldığı Deney 2'dedir.
