# 4. Kilitlenme Tespit Yöntemi

## 4.1 Bekleme grafiği

İş parçacıkları tuttukları ve bekledikleri kaynakları ortak bir takip tablosuna yazar. Dedektör iş parçacığı bu tabloyu her 100 ms’de bir okuyarak bir bekleme grafiği (wait-for graph) kurar:

| Bekleyen | Kimi bekler? |
|---|---|
| Kilit bekleyen | Kilidi tutan iş parçacığını |
| Boş tamponda bekleyen | O tampona üreten iş parçacıklarını |
| Dolu tamponda bekleyen | O tampondan tüketen iş parçacıklarını |

![Deney 3’te tespit edilen ilk kilitlenme](../grafikler/dongu.svg)

## 4.2 Tespit adımları

1. İlerleyebilecek durumdaki iş parçacıkları grafikten elenir.
2. Eleme, çıkarılacak kimse kalmayana kadar tekrarlanır.
3. Geriye kalan küme aday kilitlenmedir.
4. Aynı küme ardışık iki turda görülürse kilitlenme onaylanır. Böylece geçici beklemeler yanlış alarm üretmez.

Dedektör ayrıca aynı kilidi bekleyen iş parçacıklarını (kaynak çekişmesi) ve bir saniyeden uzun süren beklemeleri de raporlar.

## 4.3 Kurtarma

Onaylanan kilitlenmede döngü kullanıcıya gösterilir ve en çok kaynak tutan iş parçacığı kurban seçilir. Kurban kilitlerini bırakır, rastgele bir süre bekler ve yeniden dener. Rastgele bekleme, aynı çakışmanın hemen tekrarlanma olasılığını azaltır.
