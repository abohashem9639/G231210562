# 2. Tasarım Yaklaşımı

## 2.1 Genel mimari

Sistem, her biri tek bir sorumluluğu olan modüllerden oluşacak şekilde tasarlanmıştır. Bu modüler yapı hem kodun okunabilirliğini artırır hem de her bileşenin ayrı ayrı test edilip değerlendirilmesini kolaylaştırır.

| Modül | Sorumluluk |
|--------------------------|----------------------------------------------------------|
| Yapılandırma ayrıştırıcısı | Yapılandırma dosyasını okur, doğrular ve iç veri yapısına dönüştürür |
| Sınırlı tampon | Dairesel tampon, ekleme/çıkarma işlemleri ve senkronizasyon |
| Üretici | Belirli aralıklarla tamsayı üretip tampona ekleyen iş parçacığı |
| Tüketici | Tampondan eleman alan, işlemeyi simüle eden ve gerekirse başka tampona üreten iş parçacığı |
| Kilitlenme dedektörü | Kaynak takip tablosu ve periyodik kilitlenme analizi |
| Performans ölçümü | Çalışma sonunda metriklerin hesaplanması, rapor ve CSV çıktısı |
| Loglama | İş parçacığı güvenli, zaman damgalı olay kaydı |
| Yardımcılar | Zaman ölçümü, milisaniye çözünürlüklü uyuma, rastgele sayı, CPU süresi |

Programın yaşam döngüsü şu adımlardan oluşur: yapılandırma dosyası okunur ve doğrulanır; tamponlar ve her iş parçacığı için bir bağlam (context) yapısı oluşturulur; kilitlenme dedektörü başlatılır; ardından tüm üretici ve tüketici iş parçacıkları başlatılır. Ana iş parçacığı yapılandırmada belirtilen süre boyunca bekler ve her beş saniyede bir tampon doluluklarını ve ilerlemeyi gösteren bir durum satırı yazar. Süre dolduğunda (veya kullanıcı Ctrl+C ile programı durdurduğunda) ortak bir "çalışıyor" bayrağı indirilir, bekleyen iş parçacıkları uyandırılır, tümü beklenerek (join) sonlandırılır ve performans raporu üretilir.

## 2.2 Yapılandırma dosyası

Yapılandırma dosyası proje tanımındaki biçimi birebir destekler: tampon boyutları (örneğin "A[22]"), çalışma süresi ("t:20"), üretici bağlantıları ("P1>A"), tüketici bağlantıları ("A>C1"), hem tüketen hem üreten ara iş parçacıkları ("B>C3>A") ve iş parçacığı periyotları ("P1:2", milisaniye). Satırlardaki boşluklar ve "//" ile başlayan yorumlar yok sayılır.

Dosya üç geçişte okunur: önce tampon ve süre tanımları, sonra bağlantılar, en son zamanlamalar. Böylece satırların dosyadaki sırası önemli olmaz. Okuma sırasında tanımsız tampon kullanımı, zamanlaması eksik iş parçacığı, geçersiz sayılar ve tekrar eden tanımlar satır numarasıyla birlikte hata olarak bildirilir. Üreticisi olmayan veya tüketicisi olmayan tamponlar ise kalıcı beklemeye yol açacağı için uyarı olarak gösterilir.

Deney 3'teki "kilitleri ters sırada alma" senaryosunu kurabilmek için biçime küçük bir uzantı eklenmiştir: "A+B>C1" satırı, C1 tüketicisinin A ve B tamponlarının kilitlerini bu sırayla ve iç içe aldığını; "B+A>C2" ise aynı kilitlerin ters sırada alındığını belirtir.

## 2.3 İş parçacığı modeli

Yapılandırmadaki her iş parçacığı, bağlantılarına göre dört rolden birini üstlenir:

- **Üretici:** Girdisi yoktur. Periyodu kadar uyur, bir tamsayı üretir ve çıktı tamponuna ekler. Üretilen değer, hangi üreticiden geldiği loglarda okunabilsin diye üretici numarasını ve sıra numarasını içerir.
- **Tüketici:** Çıktısı yoktur. Tampondan bir eleman alır (eleman tampondan silinir) ve hesaplamayı simüle etmek için periyodu kadar uyur.
- **Ara iş parçacığı:** Bir tampondan tüketir, elemanı işler ve sonucu başka bir tampona üretir. Veri hattı (pipeline) ve döngüsel bağımlılık senaryoları bu rolle kurulur.
- **Çoklu girdili tüketici:** Birden fazla tamponun kilidini iç içe alır ve her birinden bir eleman tüketir; kilitlenme deneyinde kullanılır.

Proje tanımında zamanlamanın sleep() ile yapılması istenmektedir. Ancak sleep() saniye çözünürlüğünde çalışırken yapılandırmadaki periyotlar milisaniye cinsindendir; bu nedenle aynı amaçla nanosaniye çözünürlüklü uyuma fonksiyonu (nanosleep) kullanılmıştır.

## 2.4 Paylaşılan tampon

Her tampon, sabit kapasiteli dairesel (circular) bir dizi olarak gerçekleştirilmiştir. Baş ve son göstergeleri sayesinde ekleme ve çıkarma işlemleri sabit sürede yapılır. Tamponda saklanan her eleman, değerinin yanında tampona giriş zamanını da taşır; böylece bir elemanın tamponda ne kadar beklediği ölçülebilir. Tamponun iç durumu yalnızca tampona ait mutex tutulurken değiştirilir; doluluk sayısı ayrıca atomik tutulur ki dedektör ve durum satırı kilit almadan yaklaşık bir değer okuyabilsin. Senkronizasyonun ayrıntıları "Senkronizasyon tasarımı" bölümünde açıklanmaktadır.

## 2.5 Ölçüm ve loglama

Her iş parçacığı kendi metriklerini (üretilen/tüketilen eleman sayısı, kilit bekleme süresi, bloke olma sayısı ve süresi, elemanların tamponda bekleme süresi, kurban seçilme sayısı) kendi bağlam yapısında tutar. Bu alanlara yalnızca ilgili iş parçacığı yazdığı ve ana iş parçacığı bunları ancak tüm iş parçacıkları sonlandıktan sonra okuduğu için ek bir kilide gerek yoktur; böylece ölçüm işlemi senkronizasyon maliyeti eklemez. Zaman ölçümleri, sistem saatinin değişmesinden etkilenmeyen monoton saatle yapılır.

Loglama modülü her satırı programın başından itibaren geçen milisaniye ile damgalar ve kendi mutex'iyle korunduğu için farklı iş parçacıklarının satırları birbirine karışmaz. Dört log seviyesi vardır: özet (başlangıç, bitiş, kilitlenmeler), olaylar (üretim ve tüketim), kilit olayları (kilit alma, bırakma, koşul beklemeleri) ve ayrıntı (kaynak çekişmesi örnekleri). Ekrana ve log dosyasına farklı seviyeler yazılabilir; böylece 60 saniyelik deneylerde terminal okunabilir kalırken tüm olaylar dosyada saklanır.

Çalışma sonunda iş parçacığı ve tampon bazında tablolar ile özet metrikler raporlanır; aynı sonuçlar deneylerin karşılaştırılabilmesi için bir CSV dosyasına da satır olarak eklenir.
