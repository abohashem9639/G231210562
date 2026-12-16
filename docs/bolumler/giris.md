# 1. Giriş

Modern işletim sistemlerinde ve uygulamalarda birden fazla iş parçacığının (thread) aynı anda çalışması, işlemci kaynaklarının verimli kullanılmasını ve uzun süren işlerin birbirini beklemeden ilerlemesini sağlar. Ancak eşzamanlılık beraberinde ciddi sorunlar da getirir: paylaşılan verilere aynı anda erişen iş parçacıkları yarış durumlarına (race condition) yol açabilir, yanlış tasarlanmış kilitleme düzenleri ise iş parçacıklarının birbirini sonsuza kadar beklediği kilitlenme (deadlock) durumlarına neden olabilir. Bu nedenle eşzamanlı sistemlerin hem doğru senkronize edilmesi hem de olası kilitlenmelerin izlenip tespit edilmesi gerekir.

Üretici–tüketici (producer–consumer) problemi bu sorunları incelemek için kullanılan klasik bir modeldir. Üretici iş parçacıkları veri üretip ortak bir tampona yazar, tüketici iş parçacıkları ise bu tampondan veri alarak işler. Tamponun kapasitesi sınırlı olduğu için üreticiler tampon doluyken, tüketiciler ise tampon boşken beklemek zorundadır. Görev kuyrukları, veri hatları (data pipeline), iş sıralayıcılar ve paylaşılan kaynak yönetimi gibi gerçek dünya sistemlerinin büyük bölümü bu modelin bir türevidir.

Bu projede C dili ve POSIX iş parçacıkları (pthread) kullanılarak, yapılandırma dosyasıyla tanımlanan çok sayıda üretici, tüketici ve ara iş parçacığının birden fazla sınırlı tampon üzerinde eşzamanlı çalıştığı bir sistem tasarlanmış ve gerçekleştirilmiştir. Sistemin temel bileşenleri şunlardır:

- Ekleme, çıkarma ve dolu/boş kontrollerini destekleyen, mutex ve koşul değişkenleriyle korunan sınırlı tampon yapısı,
- Tampon boyutlarını, iş parçacığı türlerini, bağlantılarını ve zamanlamalarını okuyan yapılandırma dosyası ayrıştırıcısı,
- Döngüsel beklemeyi, bloke olmuş iş parçacıklarını ve kaynak çekişmesini tespit eden, bekleme grafiği (wait-for graph) tabanlı kilitlenme dedektörü,
- Verim, bekleme süreleri, bloke olma süreleri, CPU kullanımı ve kilitlenme sıklığını ölçen performans analizi modülü,
- Üretim, tüketim, kilit alma/bırakma ve kilitlenme olaylarını kaydeden iş parçacığı güvenli loglama modülü.

Projenin amacı; çok iş parçacıklı bir uygulamayı doğru senkronizasyonla geliştirmek, iş parçacığı davranışını gözlemlemek, kilitlenmeleri tespit edip kullanıcıya göstermek ve sistemin performansını farklı iş yükleri altında ölçmektir. Bu amaçla sistem, düşük yük, yüksek yük, yapay kilitlenme, darboğaz ve döngüsel bağımlılık senaryolarını içeren beş deney altında 60'ar saniye çalıştırılmış ve sonuçlar değerlendirilmiştir.

Raporun devamında önce sistemin genel tasarım yaklaşımı, ardından senkronizasyon tasarımı ve kilitlenme tespit yöntemi açıklanmakta, son olarak deneyler, performans değerlendirmesi ve sonuçlar sunulmaktadır.
