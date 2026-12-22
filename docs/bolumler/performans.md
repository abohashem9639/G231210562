# 6. Performans Değerlendirmesi

## 6.1 Verim

![Deneylere göre verim](../grafikler/verim.png)

- **Düşük ve yüksek yük:** Verim, teorik sınırın (200 ve 1000 eleman/sn) yaklaşık %98,5’ine ulaşmıştır. Senkronizasyonun maliyeti ihmal edilebilir düzeydedir.
- **Darboğaz:** Verim üreticilerin hızıyla (80 eleman/sn) sınırlıdır. Tüketici sayısını artırmak sonucu değiştirmez.
- **Döngüsel:** Her eleman ortalama üç kez tüketildiği için verim, üreticilerin hızının (20 eleman/sn) yaklaşık üç katıdır. Bu değer çalıştırmaya göre değişir: A’daki elemanı ara iş parçacığının mı yoksa son tüketicinin mi alacağı uyanma sırasına bağlıdır. 40 saniyelik ek denemelerde verim 21–60 eleman/sn arasında ölçülmüştür.
- **Kilitlenme:** Verim 6,24 eleman/sn’ye düşmüştür; iş parçacıkları zamanlarının çoğunu kilit bekleyerek geçirmiştir.

## 6.2 Bekleme süreleri

![Ortalama kilit bekleme ve bloke süreleri (logaritmik eksen)](../grafikler/bekleme_sureleri.png)

İş parçacığı sayısı 4’ten 20’ye çıkınca kilit bekleme süresi yaklaşık dört katına çıkmıştır, ancak hâlâ 0,02 ms’nin altındadır. Deney 4 ve 5’te sorun kilit çekişmesi değildir: tamponlar çoğunlukla boştur ve tüketiciler veri bekler.

## 6.3 Bloke oranı

![İş parçacıklarının bloke kalma oranı](../grafikler/bloke_orani.png)

Üretim ve tüketim hızları dengeliyken bloke oranı sıfıra yakındır. Üreticiler yavaş kaldığında oran %65–78’e çıkar. Deney 3’teki düşük oran yanıltıcıdır, çünkü oradaki beklemelerin çoğu bu orana dahil edilmeyen kilit beklemesidir.

## 6.4 Kilitlenme sıklığı

Kilitlenme yalnızca Deney 3’te oluşmuştur: 60 saniyede 299, yani dakikada yaklaşık 300. Dedektör 100 ms’de bir çalışır ve iki tur onay ister; bu nedenle yaklaşık her 200 ms’de bir kilitlenme tespit edilir. Sıklığı belirleyen, dedektörün tepki süresidir.

Deney 5’te döngüsel veri akışına rağmen kilitlenme oluşmamıştır. Yalnızca A’dan tüketen iki iş parçacığı A’yı sürekli boşaltarak döngüyü kırar.

## 6.5 CPU kullanımı

CPU kullanımı tüm deneylerde %1–4,3 arasındadır. Bekleyen iş parçacıkları uyuduğu için bloke oranı yüksek deneylerde bile kullanım düşük kalmıştır.
