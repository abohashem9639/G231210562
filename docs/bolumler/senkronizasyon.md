# 3. Senkronizasyon Tasarımı

## 3.1 Giriş ve Paylaşılan Durumun Kapsamı
Çok iş parçacıklı üretici-tüketici mimarilerinde eşzamanlılığın temel riski, paylaşılan bellek yapılarının tutarsız ara durumlarda gözlemlenmesidir. İncelenen sistemde üretici (`P`) ve tüketici (`C`) iş parçacıkları `A` ve `B` tamponları üzerinde eşzamanlı çalışır. Her tampon yalnızca ham veri dizisinden ibaret değildir; yazma ve okuma indeksleri, mevcut eleman sayacı, kapasite bilgisi ve aktif kilit sahipliği kayıtları da paylaşılan durumun parçasıdır. Bu alanların tamamı senkronizasyon sınırları içinde ele alınmadığında, tek bir adımın yarım kalması tüm iş parçacıklarının mantıksal bütünlüğünü bozabilir.

## 3.2 Karşılıklı Dışlama ve Kritik Bölge Koruması
Kritik bölge, paylaşılan tampon meta verilerinin okunduğu, güncellendiği veya tampona eleman yerleştirilip alındığı yürütme adımlarını kapsar. `src/buffer.c` katmanında tanımlanan karşılıklı dışlama kilitleri (`pthread_mutex_t`), bu kritik bölgelere aynı anda yalnızca tek bir iş parçacığının girmesini garanti eder. Böylece iki üreticinin aynı yuvaya yazması, bir üreticinin yazarken tüketicinin yarım oluşmuş veriyi okuması veya sayaçların kayması gibi bozulmalar önlenir.

Metinsel akış diyagramı şu şekilde özetlenebilir:
`[İş Parçacığı] -> (Mutex Edinimi) -> [Kritik Bölge: İndeks/Sayaç/Tampon İşlemi] -> (Mutex Bırakımı)`.

Kritik bölgenin dar tutulması da tasarımın önemli bir parçasıdır. Ağır hesaplamaların veya uzun beklemelerin kilit altında yapılmaması, hem çekişme süresini azaltır hem de dedektörün sistem durumunu daha sağlıklı yorumlamasını sağlar.

## 3.3 Koşul Değişkenleri ve Yarış Durumlarının Önlenmesi
Karşılıklı dışlama tek başına kapasite sınırlarını yönetmez; tampon doluyken üreticinin, boşken tüketicinin ne yapacağını belirlemek için koşul değişkenleri (`bos_degil` ve `dolu_degil`) kullanılır. Bu yapı, meşgul bekleme (busy-waiting) yerine iş parçacığını uyutup uygun durum oluştuğunda uyandırarak CPU tüketimini düşük tutar (tüm deneylerde CPU kullanımı %1–4,3 arasında kalmıştır).

Koşul değişkeni beklemelerinin `if` yerine `while` döngüsü içinde sınanması zorunludur. Yalancı uyanmalar (spurious wakeup), yayın/sinyal sonrası başka bir iş parçacığının koşulu erkenden tüketmesi veya uyanma anı ile kilit edinme anı arasında tampon durumunun değişmesi (TOCTOU / kontrol-ve-kullan yarışları) ancak döngüsel yeniden doğrulama ile engellenir. Koşul sınamasının mutex koruması altında kalması, uyanma sinyallerinin kaybolması riskini de ortadan kaldırır.

## 3.4 Zaman Aşımlı Kilit Alma (`pthread_mutex_timedlock`) Gerekçesi
Kilitlenme tespiti ve kurtarma mekanizmasının bulunduğu bir sistemde, tampon veya kaynak kilitlerinin süresiz bloklanması istenmeyen bir yan etki doğurur. Kilitlenme tespiti mantıksal olarak kaynak takip tablosu üzerinden yürütülür; ancak kilit edinmeye çalışan iş parçacığının `pthread_mutex_timedlock` ile 20 ms'lik sonlu bir zaman aşımı kullanması, iş parçacığına periyodik olarak uyanıp durum denetimi yapma imkânı verir.

Bu 20 ms'lik pencere dolduğunda iş parçacığı iki temel kontrolü gerçekleştirir: (i) kendisinin kilitlenme dedektörü tarafından kurban seçilip seçilmediği ve (ii) programın genel kapanış/sonlanma sinyali alıp almadığı. Dolayısıyla `pthread_mutex_timedlock`, kilitlenmeyi bulmanın birincil algoritması değil; bekleyen iş parçacığının geri çekilme kararlarına ve temiz kapanışa duyarlı kalmasını sağlayan denetim mekanizmasıdır.

## 3.5 Tampon Beklemeleri ile Kilit Çekişmesinin Ayrımı
Performans yorumunda tampon kaynaklı beklemeler ile kilit edinme gecikmeleri birbirinden ayrılmalıdır. Tampon dolu veya boş olduğunda ortaya çıkan bekleme süreleri, iş akışının doğal kapasite uyumunu yansıtır; buna karşılık kilit çekişmesi, birden fazla iş parçacığının aynı kaynağa aynı anda erişmeye çalışmasından doğar. Raporlamada bu iki metriğin karıştırılmaması, darboğazın yanlışlıkla senkronizasyon ilkelinde aranmasını önler.
