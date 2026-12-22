# 5. Deneyler

Deneyler Linux (x86-64, 2 çekirdek) üzerinde, her biri 60 saniye olacak şekilde çalıştırılmıştır.

## 5.1 Yapılandırmalar

| Deney | Üreticiler | Tüketiciler | Tampon |
|---|---|---|---|
| 1 – Düşük yük | 2 (10 ms) | 2 (10 ms) | A[6] |
| 2 – Yüksek yük | 10 (10 ms) | 10 (10 ms) | A[20] |
| 3 – Kilitlenme | 4 (10 ms) | 4’ü iki kilidi zıt sırada alır, 1’i yalnızca A | A[5], B[5] |
| 4 – Darboğaz | 4 (50 ms) | 10 (10 ms) | A[5] |
| 5 – Döngüsel | 2 (100 ms) | 2’si A→B, 6’sı B→A, 2’si yalnızca A | A[5], B[5] |

## 5.2 Sonuçlar

| Metrik | Deney 1 | Deney 2 | Deney 3 | Deney 4 | Deney 5 |
|---|---|---|---|---|---|
| Üretilen eleman | 11 832 | 59 200 | 381 | 4 784 | 3 594 |
| Tüketilen eleman | 11 832 | 59 199 | 375 | 4 784 | 3 592 |
| Verim (eleman/sn) | 197,02 | 985,93 | 6,24 | 79,67 | 59,77 |
| Ort. kilit bekleme (ms) | 0,0043 | 0,0186 | 299,28 | 0,0113 | 0,0062 |
| Ort. bloke süresi (ms) | 0,112 | 0,106 | 471,23 | 115,12 | 156,53 |
| Bloke oranı (%) | 0,06 | 0,05 | 16,73 | 65,65 | 78,14 |
| CPU kullanımı (%) | 1,44 | 4,30 | 1,10 | 1,00 | 1,07 |
| Kilitlenme sayısı | 0 | 0 | 299 | 0 | 0 |
| Çözülemeyen kilitlenme | 0 | 0 | 0 | 0 | 0 |

**Kilit bekleme**, tampon kilidini almak için geçen süredir. **Bloke süresi**, tamponun dolu veya boş olması nedeniyle geçen süredir.

Üretilen ve tüketilen sayılar arasındaki küçük farklar kayıp değildir; süre dolduğunda tamponda kalan elemanlardır.
