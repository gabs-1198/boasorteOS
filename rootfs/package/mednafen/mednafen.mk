################################################################################
#
# mednafen
#
################################################################################

MEDNAFEN_VERSION = 1.32.1
MEDNAFEN_SOURCE = mednafen-$(MEDNAFEN_VERSION).tar.xz
MEDNAFEN_SITE = https://mednafen.github.io/releases/files
MEDNAFEN_LICENSE = GPL-2.0+
MEDNAFEN_LICENSE_FILES = COPYING
MEDNAFEN_DEPENDENCIES = sdl2 zlib flac libsndfile host-pkgconf

MEDNAFEN_CONF_OPTS = \
	--disable-alsa \
	--disable-alsatest \
	--disable-pulseaudio \
	--disable-jack \
	--disable-debugger

$(eval $(autotools-package))
