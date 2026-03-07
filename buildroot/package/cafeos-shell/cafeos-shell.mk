################################################################################
#
# cafeos-shell
#
################################################################################

CAFEOS_SHELL_VERSION = 1.0
CAFEOS_SHELL_SITE = $(BR2_EXTERNAL_CAFEOS_PATH)/../src/shell
CAFEOS_SHELL_SITE_METHOD = local
CAFEOS_SHELL_DEPENDENCIES = qt6base

$(eval $(cmake-package))
