# 1. Giriş

Üretici–tüketici problemi, eşzamanlı programlamanın klasik örneklerinden biridir. Üreticiler ortak bir tampona veri yazar, tüketiciler bu veriyi alıp işler. Tamponun kapasitesi sınırlı olduğu için iş parçacıkları birbirini beklemek zorundadır. Yanlış senkronizasyon yarış durumlarına, yanlış kilit sırası ise kilitlenmeye (deadlock) yol açar.

Bu projede, C dili ve POSIX iş parçacıklarıyla (pthread) bu problemi birden fazla tampon üzerinde çalıştıran bir sistem geliştirilmiştir. Sistem:

- iş parçacıklarını ve tamponları bir yapılandırma dosyasından kurar,
- ortak tamponlara erişimi mutex ve koşul değişkenleriyle düzenler,
- çalışma sırasında oluşan kilitlenmeleri tespit eder, kullanıcıya gösterir ve çözer,
- verim, bekleme süresi, CPU kullanımı ve kilitlenme sıklığını ölçer.

Sistem, 60’ar saniyelik beş deneyle değerlendirilmiştir.
