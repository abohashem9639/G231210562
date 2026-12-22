# 2. Tasarım Yaklaşımı

## 2.1 Genel mimari

Sistem, her birinin tek bir sorumluluğu olan modüllerden oluşur. Üreticiler ve tüketiciler yalnızca tamponlar üzerinden haberleşir; dedektör ise onları dışarıdan izler.

![Sistemin genel mimarisi](../grafikler/mimari.svg)

Program şu adımlarla çalışır:

1. Yapılandırma dosyası okunur ve doğrulanır.
2. Tamponlar, dedektör ve iş parçacıkları başlatılır.
3. Belirtilen süre boyunca her beş saniyede bir durum satırı yazılır.
4. Süre dolunca bekleyen iş parçacıkları uyandırılır, hepsi sonlandırılır ve performans raporu üretilir.

## 2.2 Yapılandırma dosyası

Proje tanımındaki biçim aynen desteklenir. Hatalı satırlar, satır numarasıyla birlikte bildirilir.

| Örnek | Anlamı |
|---|---|
| `A[22]` | 22 elemanlık A tamponu |
| `t:20` | Çalışma süresi (saniye) |
| `P1>A` | P1, A tamponuna üretir |
| `A>C1` | C1, A tamponundan tüketir |
| `B>C3>A` | C3, B’den tüketir ve A’ya üretir |
| `P1:2` | P1’in periyodu (milisaniye) |
| `A+B>C1` | C1, A ve B kilitlerini bu sırayla iç içe alır |

Son satır projeye eklenen küçük bir uzantıdır; Deney 3’te kilitleri ters sırada almak için gereklidir.

## 2.3 Temel tasarım kararları

- **Dairesel tampon:** Ekleme ve çıkarma sabit sürede yapılır.
- **Milisaniyelik uyuma:** Periyotlar milisaniye cinsinden olduğu için saniye çözünürlüklü `sleep` yerine `nanosleep` kullanılmıştır.
- **Kilitsiz ölçüm:** Her iş parçacığı kendi metriklerini tutar; ölçüm ek kilit gerektirmez.
- **Güvenli loglama:** Log satırları zaman damgalıdır ve ayrı bir mutex ile korunur, bu yüzden birbirine karışmaz.
