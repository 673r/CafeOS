################################################################################
#
# cemu - Wii U Emulator
#
################################################################################

CEMU_VERSION = 2.0-71
CEMU_SITE = $(call github,cemu-project,Cemu,v$(CEMU_VERSION))
CEMU_LICENSE = MPL-2.0
CEMU_LICENSE_FILES = LICENSE.txt
CEMU_DEPENDENCIES = qt6base boost glslang libzip zlib openssl libcurl

CEMU_CONF_OPTS = \
	-DCMAKE_BUILD_TYPE=Release \
	-DENABLE_OPENGL=ON \
	-DENABLE_VULKAN=OFF \
	-DPORTABLE=OFF \
	-DCMAKE_INSTALL_PREFIX=/opt/cafeos

define CEMU_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/bin/Cemu_release $(TARGET_DIR)/opt/cafeos/bin/cemu
	$(INSTALL) -d -m 0755 $(TARGET_DIR)/opt/cafeos/share/cemu
	cp -r $(@D)/bin/resources $(TARGET_DIR)/opt/cafeos/share/cemu/ || true
endef

$(eval $(cmake-package))
