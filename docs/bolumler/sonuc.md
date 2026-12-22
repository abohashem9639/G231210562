# 7. Sonuç

Projede, birden fazla tampon üzerinde çalışan, kilitlenmeleri tespit edip çözebilen bir üretici–tüketici sistemi geliştirilmiş ve beş deneyle sınanmıştır.

- **Doğruluk:** Hiçbir deneyde eleman kaybolmamış veya iki kez tüketilmemiştir.
- **Performans:** Dengeli yükte verim teorik sınıra çok yakındır; dengesiz yükte verimi en yavaş aşama belirler.
- **Kilitlenme:** Tespit edilen 299 kilitlenmenin tamamı çözülmüştür.

En önemli ders, kilitlenmeyi çözmenin de pahalı olduğudur: sistem çalışmaya devam etse bile verim yaklaşık 6 eleman/sn’ye düşmüştür. Bu nedenle gerçek sistemlerde önce önleme tercih edilmelidir. Tüm iş parçacıklarının kilitleri aynı sırada alması, bu kilitlenmeyi baştan engeller.

Sistemin başlıca sınırlılığı, kilitlenmenin yaklaşık 100–200 ms gecikmeyle tespit edilmesidir. İleride kilit sıralamasıyla önleme, Banker algoritmasıyla kaçınma ve yüke göre değişen dedektör periyodu eklenebilir.
