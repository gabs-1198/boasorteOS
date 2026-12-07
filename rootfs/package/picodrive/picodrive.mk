################################################################################
#
# picodrive
#
################################################################################

PICODRIVE_VERSION = v2.04
PICODRIVE_SITE = https://github.com/notaz/picodrive.git
PICODRIVE_SITE_METHOD = git
PICODRIVE_GIT_SUBMODULES = YES
PICODRIVE_LICENSE = MAME-like / GPL-2.0
PICODRIVE_LICENSE_FILES = COPYING
PICODRIVE_DEPENDENCIES = zlib libpng

ifeq ($(BR2_PACKAGE_SDL2),y)
PICODRIVE_DEPENDENCIES += sdl2
else ifeq ($(BR2_PACKAGE_SDL),y)
PICODRIVE_DEPENDENCIES += sdl
endif

define PICODRIVE_CONFIGURE_CMDS
	(cd $(@D); \
		PATH="$(STAGING_DIR)/usr/bin:$$PATH" \
		$(TARGET_CONFIGURE_OPTS) \
		./configure \
			--platform=generic \
			--sound-drivers=sdl \
			--with-zlib=yes \
	)
endef

define PICODRIVE_BUILD_CMDS
	$(HOST_MAKE_ENV) $(MAKE) -C $(@D)/cpu/cyclone \
		CC="$(HOSTCC)" \
		CXX="$(HOSTCXX)" \
		CONFIG_FILE=../cyclone_config.h \
		Cyclone.s
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) \
		CC="$(TARGET_CC)" \
		CXX="$(TARGET_CXX)" \
		AS="$(TARGET_AS)" \
		LD="$(TARGET_CC)" \
		picodrive
endef

define PICODRIVE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/picodrive $(TARGET_DIR)/usr/bin/picodrive
endef

$(eval $(generic-package))
