# CafeOS Makefile - Kolay build yönetimi

.PHONY: help docker-build docker-up docker-down docker-shell buildroot-config buildroot-build utm-iso clean

help:
	@echo "CafeOS Build Commands:"
	@echo "  make docker-build     - Build Docker image"
	@echo "  make docker-up        - Start Docker container"
	@echo "  make docker-down      - Stop Docker container"
	@echo "  make docker-shell     - Connect to container"
	@echo "  make buildroot-config - Configure Buildroot"
	@echo "  make buildroot-build  - Full system build"
	@echo "  make utm-iso          - Build bootable ISO for UTM"
	@echo "  make clean            - Clean build outputs"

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

utm-iso:
	@echo "Building bootable ISO for UTM..."
	@echo "This will create a x86_64 ISO image that can boot in UTM"
	docker-compose exec cafeos-builder bash -c "\
		cd /home/builder/buildroot && \
		make qemu_x86_64_defconfig && \
		echo 'BR2_TARGET_ROOTFS_ISO9660=y' >> .config && \
		echo 'BR2_TARGET_ROOTFS_ISO9660_BOOT_MENU=\"CafeOS Linux\"' >> .config && \
		echo 'BR2_TARGET_ROOTFS_ISO9660_HYBRID=y' >> .config && \
		echo 'BR2_TARGET_GRUB2=y' >> .config && \
		echo 'BR2_TARGET_GRUB2_BUILTIN_MODULES=\"boot linux ext2 fat part_msdos part_gpt normal iso9660 biosdisk\"' >> .config && \
		echo 'BR2_PACKAGE_QT6=y' >> .config && \
		echo 'BR2_PACKAGE_QT6BASE=y' >> .config && \
		echo 'BR2_PACKAGE_QT6BASE_GUI=y' >> .config && \
		echo 'BR2_PACKAGE_QT6BASE_WIDGETS=y' >> .config && \
		echo 'BR2_PACKAGE_MESA3D=y' >> .config && \
		echo 'BR2_PACKAGE_MESA3D_OPENGL_GLX=y' >> .config && \
		make olddefconfig && \
		make -j\$$(nproc)"
	@echo ""
	@echo "✅ ISO image ready!"
	@echo "📁 Location: buildroot/output/images/rootfs.iso9660"
	@echo ""
	@echo "🚀 To use in UTM:"
	@echo "1. Open UTM"
	@echo "2. Create new VM → Other"
	@echo "3. Select 'CD/DVD Image'"
	@echo "4. Browse to: buildroot/output/images/rootfs.iso9660"
	@echo "5. Configure: x86_64, 4GB RAM, 4 CPU cores"
	@echo "6. Boot and test!"

clean:
	docker-compose exec cafeos-builder bash -c "cd /home/builder/buildroot && make clean"
