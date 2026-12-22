# 4. Kilitlenme Tespit Yöntemi

## 4.1 Kaynak Çekişmesi ve Bekleme Grafiği (Wait-for Graph)
`configs/deney3.cfg` senaryosunda yer alan ters sıralı kilit talepleri (`A+B>C1` ve `B+A>C2` örüntüsü), iş parçacıklarının birbirinin elindeki kaynakları beklemesine yol açarak klasik döngüsel bekleme zemini oluşturur. `src/deadlock.c` bileşeni, kaynak takip tablosundan anlık bir bekleme grafiği (wait-for graph) kurar. Bu grafikte yalnızca kilit sahipliğine dayalı kenarlar değil, tampon durumundan kaynaklanan boş/dolu tampon bekleme kenarları da yer alır; böylece hem doğrudan kilit döngüleri hem de kapasite kaynaklı zincirleme beklemeler görünür hale gelir.

Metinsel grafik gösterimi:
`(Bekleyen İş Parçacığı) --[Kilit veya Boş/Dolu Tampon]--> (Tutucu/Engelleyici Küme)`.
Deney 3'teki ilk kayıtta (`#1`, 200. ms) `A` için 5, `B` için 4 iş parçacığının çekiştiği ve `C1 -[B]-> C2 -[A]-> C1` döngüsünün oluştuğu; bir sonraki `#2` kaydında ise döngünün `C1 -[B]-> C4 -[A]-> C1` biçimine evrildiği izlenmiştir.

## 4.2 Sabit Nokta (Fixpoint) Analizi ve İki Tur Onay
Bekleme grafiğindeki her döngü kalıcı bir kilitlenme anlamına gelmeyebilir; zamanlama sapmaları geçici beklemeler üretebilir. Bu nedenle dedektör, sabit nokta (fixpoint) indirgemesi uygular:

1. Mevcut grafikte ilerleyebilecek durumda olan (beklemesi çözülebilir veya engelleyici kümesi boşalan) iş parçacıkları ve bunlara bağlı kenarlar aşamalı olarak elenir.
2. Kalan alt kümede hiçbir düğüm elenemez hale geldiğinde, kararlı kalan küme aday kilitlenme kümesi (sabit nokta) olarak kabul edilir.

Geçici gecikmelerin yanlış pozitif üretmesini engellemek için aday küme tek bir anlık okumayla kesinleştirilmez; ardışık analiz turlarında doğrulanır (iki tur onay yaklaşımı). Deney 3 koşusunda 600 analiz turu yürütülmüş ve 299 kilitlenme olayı raporlanmıştır.

## 4.3 Uzun Bloke Uyarıları ve Gözlemlenebilirlik
Kilitlenme tespiti çalışırken, normalden uzun süren beklemeler erken uyarı mekanizmasıyla izlenir. Özellikle 1 saniyeden uzun süren bloke durumları için uzun bloke uyarısı üretilir (Deney 3'te 58 uyarı kaydedilmiştir). Bu uyarılar, döngü henüz tam onaylanmamış olsa bile sistemdeki çekişme şiddetini ve olası darboğazları raporlamaya yardımcı olur.

## 4.4 Kurban Seçimi, Rastgele Geri Çekilme ve Kurtarma
Sabit nokta ve onay adımlarıyla kilitlenme doğrulandığında, döngüyü kırmak için bir kurban iş parçacığı seçilir. Kurban seçme ölçütü olarak öncelikli yaklaşım, en çok kaynak tutan iş parçacığının belirlenmesidir; çünkü bu kaynağın serbest bırakılması tek hamlede birden fazla bekleyen kenarı çözme potansiyeli taşır.

Seçilen kurban, ilgili kilitleri bırakıp geri çekilir; ardışık denemelerde aynı iş parçacıklarının yeniden kilitlenip senkronize çakışma (livelock) üretmesini önlemek için geri çekilme sonrasında rastgele geri çekilme (random backoff) uygulanır. Bekleyen iş parçacıkları ise `pthread_mutex_timedlock` (20 ms) dönüşlerinde kurban bayrağını ve kapanış durumunu kontrol ederek güvenli biçimde yeniden dener veya sonlanır. Deney 3 sonunda 299 kurban seçimine karşılık çözülemeyen kalıcı bloke sayısı 0 ve atılan eleman sayısı 0 olarak gerçekleşmiştir (toplam 381 üretim, 375 tüketim, 6,24 eleman/sn verim).
