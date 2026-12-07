################################################################################
#
# mgba
#
################################################################################

MGBA_VERSION = 0.10.5
MGBA_SITE = $(call github,mgba-emu,mgba,$(MGBA_VERSION))
MGBA_LICENSE = MPL-2.0
MGBA_LICENSE_FILES = LICENSE
MGBA_DEPENDENCIES = sdl2 zlib libpng

MGBA_CONF_OPTS = \
	-DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
	-DCMAKE_BUILD_TYPE=Release \
	-DBUILD_SDL=ON \
	-DBUILD_QT=OFF \
	-DBUILD_LIBRETRO=OFF \
	-DBUILD_PYTHON=OFF \
	-DBUILD_SUITE=OFF \
	-DBUILD_TEST=OFF \
	-DUSE_GDB_STUB=OFF \
	-DUSE_DISCORD_RPC=OFF \
	-DUSE_FFMPEG=OFF \
	-DUSE_SQLITE3=OFF \
	-DUSE_ELF=OFF

$(eval $(cmake-package))
