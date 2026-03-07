# CafeOS Makefile - Kolay build yönetimi

.PHONY: help docker-build docker-up docker-down docker-shell buildroot-config buildroot-build clean

help:
	@echo "CafeOS Build Komutları:"
	@echo "  make docker-build    - Docker image'ı oluştur"
	@echo "  make docker-up       - Docker container'ı başlat"
	@echo "  make docker-down     - Docker container'ı durdur"
	@echo "  make docker-shell    - Container'a bağlan"
	@echo "  make buildroot-config - Buildroot yapılandırması"
	@echo "  make buildroot-build - Tam sistem derlemesi"
	@echo "  make clean          - Build çıktılarını temizle"

docker-build:
	docker-compose build

docker-up:
	docker-compose up -d

docker-down:
	docker-compose down

docker-shell:
	docker-compose exec cafeos-builder bash

buildroot-config:
	docker-compose exec cafeos-builder bash -c "cd /home/builder/buildroot && export BR2_EXTERNAL=/home/builder/cafeos-external && make cafeos_rpi_defconfig"

buildroot-build:
	docker-compose exec cafeos-builder bash -c "cd /home/builder/buildroot && make -j\$$(nproc)"

clean:
	docker-compose exec cafeos-builder bash -c "cd /home/builder/buildroot && make clean"
