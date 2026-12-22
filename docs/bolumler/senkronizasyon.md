# 3. Senkronizasyon Tasarımı

Her tampon bir mutex ve iki koşul değişkeniyle korunur:

| Araç | Görevi |
|---|---|
| Mutex | Tampona aynı anda tek iş parçacığının erişmesini sağlar |
| “Dolu değil” koşulu | Tampon doluyken üreticileri bekletir |
| “Boş değil” koşulu | Tampon boşken tüketicileri bekletir |

## 3.1 Karşılıklı dışlama

Tamponun göstergeleri ve eleman sayısı yalnızca mutex tutulurken değiştirilir. Böylece iki üretici aynı yere yazamaz, iki tüketici aynı elemanı alamaz. Uyuma ve işleme kilit dışında yapılır; kilit çok kısa süre tutulur. Tek istisna Deney 3’tür: kilitlenmenin yapay olarak oluşması için iki kilidin alınması arasında 2 ms beklenir.

## 3.2 Koşul değişkenleri

Bekleyen iş parçacığı uyur ve CPU harcamaz. Uyandığında koşulu bir döngü içinde yeniden denetler. Bunun iki nedeni vardır:

- iş parçacığı sinyal gelmeden de uyanabilir (spurious wakeup),
- uyanma ile kilidi alma arasında başka bir iş parçacığı tamponu değiştirmiş olabilir.

## 3.3 Zaman aşımlı kilit alma

Kilit beklerken süresiz beklemek yerine 20 ms’lik zaman aşımı kullanılır. Her zaman aşımında iş parçacığı kurban seçilip seçilmediğine ve programın kapanıp kapanmadığına bakar. Zaman aşımı kilitlenmeyi tespit etmez; yalnızca iş parçacığının dedektörün kararına uyabilmesini sağlar.
