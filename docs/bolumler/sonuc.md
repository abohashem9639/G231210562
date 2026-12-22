# 7. Sonuç

Bu projede, yapılandırma dosyasıyla tanımlanan üretici, tüketici ve ara iş parçacıklarının birden fazla sınırlı tampon üzerinde eşzamanlı çalıştığı bir sistem C dili ve POSIX iş parçacıklarıyla gerçekleştirilmiş; sisteme bekleme grafiği tabanlı bir kilitlenme dedektörü ve performans ölçüm altyapısı eklenmiştir. Sistem Linux üzerinde beş farklı senaryo altında 60'ar saniye çalıştırılarak değerlendirilmiştir.

Elde edilen temel sonuçlar şunlardır:

- **Senkronizasyon doğruluğu:** Tüm deneylerde tampona eklenen ve tampondan çıkarılan eleman sayıları tutarlıdır; kayıp veya tekrarlanan eleman gözlenmemiştir. Mutex ile karşılıklı dışlama ve koşul değişkenleriyle bekleme, yarış durumlarını önlemiş ve meşgul bekleme olmadan çalışmıştır.
- **Verim:** Düşük ve yüksek yük deneylerinde ölçülen verim (197,0 ve 985,9 eleman/sn) teorik üst sınıra (200 ve 1000 eleman/sn) çok yakındır. Bu, senkronizasyon maliyetinin sistem performansını belirgin biçimde düşürmediğini gösterir. Yük beş kat artırıldığında ortalama kilit bekleme süresi yaklaşık dört katına çıkmış, ancak milisaniyenin çok altında kalmıştır.
- **Darboğaz:** Darboğaz deneyinde verim (79,7 eleman/sn) üreticilerin toplam hızıyla (80 eleman/sn) sınırlı kalmış, tüketicilerin her biri zamanının %90'ından fazlasını boş tampon beklerken geçirmiştir. Sistemin verimini en yavaş aşama belirlemektedir.
- **Kilitlenme tespiti:** Kilitlerin ters sırada alındığı deneyde dedektör 60 saniyede 299 kilitlenmeyi tespit etmiş, her birinde döngüsel bekleme zincirini ve kaynak çekişmesini kullanıcıya göstermiş ve kurban seçerek sistemi çalışır durumda tutmuştur; çözülemeyen kilitlenme oluşmamıştır. Kilitlenme sıklığının dakikada yaklaşık 300 civarında sabitlenmesi, bu değerin kilitlerin arasındaki bekleme süresinden değil dedektörün tepki süresinden (100 ms analiz periyodu ve iki turluk onay) kaynaklandığını göstermektedir.
- **Döngüsel bağımlılık:** A ve B tamponları arasında döngüsel veri akışı bulunan deneyde kilitlenme oluşmamıştır; çünkü yalnızca A tamponunu tüketen iş parçacıkları A'nın sürekli dolu kalmasını engelleyerek döngüyü kırmaktadır. Buna karşın iş parçacıkları zamanlarının büyük bölümünü bloke durumda geçirmiştir.

Bu sonuçlardan çıkan en önemli ders, kilitlenmenin tespit edilip çözülebilse bile yüksek bir maliyeti olduğudur: kilitlenme deneyinde verim yaklaşık 6 eleman/sn'ye düşmüştür. Gerçek sistemlerde bu tür durumlar için tespit ve kurtarmadan önce önleme tercih edilmelidir. Örneğin tüm iş parçacıklarının kilitleri aynı genel sırada alması döngüsel bekleme koşulunu ortadan kaldırarak kilitlenmeyi tamamen önler.

Sistemin bazı sınırlılıkları da bulunmaktadır. Kilitlenme yalnızca iki ardışık analiz turunda doğrulandıktan sonra raporlandığı için tespit en az yaklaşık 200 ms gecikmeyle yapılır. Koşul değişkeni beklemeleri için kullanılan model, tamponun her üreticisinin veya tüketicisinin onu serbest bırakabileceğini varsayan bir yaklaşımdır. Ayrıca zamanlama ölçümleri işletim sisteminin zamanlayıcı çözünürlüğüne bağlıdır; bu nedenle deneyler Linux üzerinde yapılmıştır.

İleride sistem; kilit sıralaması ile kilitlenme önleme, Banker algoritması ile kaçınma, dedektör periyodunun yük durumuna göre uyarlanması ve kurban seçiminde öncelik veya yaş gibi ölçütlerin kullanılması gibi özelliklerle geliştirilebilir.
