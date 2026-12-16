# ---------------------------------------------------------------------------
# Üretici-Tüketici / Kilitlenme Tespiti projesi - Makefile
#
#   make            -> projeyi derler (./uretici_tuketici)
#   make calistir   -> örnek yapılandırmayla çalıştırır
#   make deneyler   -> örnek yapılandırmanın ayrıntılı terminal çıktısını ve
#                      5 deneyi (her biri 60 sn) çalıştırır; loglar loglar/,
#                      terminal çıktıları ve sonuclar.csv sonuclar/ içine
#   make hizli      -> 5 deneyi 5'er saniye çalıştırır (hızlı kontrol)
#   make temizle    -> derleme çıktılarını siler (make clean de olur)
# ---------------------------------------------------------------------------

CC      := gcc
CFLAGS  ?= -std=gnu11 -Wall -Wextra -O2 -g
CFLAGS  += -pthread -Isrc
LDFLAGS += -pthread

HEDEF   := uretici_tuketici
SRC     := $(wildcard src/*.c) $(wildcard src/common/*.c)
OBJ     := $(patsubst src/%.c,build/%.o,$(SRC))
DEP     := $(OBJ:.o=.d)

DENEYLER := deney1 deney2 deney3 deney4 deney5

.PHONY: all calistir deneyler hizli temizle clean

all: $(HEDEF)

$(HEDEF): $(OBJ)
	$(CC) $(OBJ) -o $@ $(LDFLAGS)

# Her .c dosyası build/ altında aynı klasör yapısıyla .o dosyasına derlenir.
# -MMD -MP: başlık dosyası bağımlılıkları otomatik izlenir.
build/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

-include $(DEP)

calistir: $(HEDEF)
	./$(HEDEF) configs/ornek.cfg

# Teslim için terminal çıktısı: önce örnek yapılandırma ayrıntılı (-v 2)
# çalıştırılır; böylece üretim, tüketim ve kilit alma/bırakma olayları
# terminal çıktısında görünür. Ardından 5 deney özet modunda çalışır.
deneyler: $(HEDEF)
	@mkdir -p loglar sonuclar
	@echo "===== ornek (ayrintili, 3 sn) ====="
	@./$(HEDEF) -v 2 -t 3 -l loglar/ornek.log configs/ornek.cfg > sonuclar/ornek_terminal.txt
	@for d in $(DENEYLER); do \
		echo "===== $$d ====="; \
		./$(HEDEF) -v 0 -l loglar/$$d.log -c sonuclar/sonuclar.csv configs/$$d.cfg \
			| tee sonuclar/$${d}_terminal.txt; \
	done

hizli: $(HEDEF)
	@mkdir -p loglar sonuclar
	@for d in $(DENEYLER); do \
		echo "===== $$d (5 sn) ====="; \
		./$(HEDEF) -v 0 -t 5 -l loglar/$$d.log configs/$$d.cfg; \
	done

temizle clean:
	rm -rf build $(HEDEF) $(HEDEF).exe cikti.log
