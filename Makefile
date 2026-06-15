BUILD_DIR := build
GENERATOR := MinGW Makefiles
LATINO_PATH ?= C:/Program Files/Latino
LATINO_LIBC ?= $(LATINO_PATH)/lib
LATINO_INCLUDE ?= $(LATINO_PATH)/include
INSTALL_PREFIX ?= $(LATINO_PATH)
LATINO_PATH_NORM := $(subst \,/,$(LATINO_PATH))
LATINO_LIBC_NORM := $(subst \,/,$(LATINO_LIBC))
LATINO_INCLUDE_NORM := $(subst \,/,$(LATINO_INCLUDE))
INSTALL_PREFIX_NORM := $(subst \,/,$(INSTALL_PREFIX))

.PHONY: all configure build install install-local install-strip clean distclean rebuild

all: build

configure:
	mkdir -p "$(BUILD_DIR)"
	cmake -S . -B "$(BUILD_DIR)" -G "$(GENERATOR)" \
		-DCMAKE_INSTALL_PREFIX="$(INSTALL_PREFIX_NORM)" \
		-DLATINO_PATH="$(LATINO_PATH_NORM)" \
		-DLATINO_LIBC="$(LATINO_LIBC_NORM)" \
		-DLATINO_INCLUDE="$(LATINO_INCLUDE_NORM)"

build: configure
	cmake --build "$(BUILD_DIR)" --target all

install: configure
	cmake --build "$(BUILD_DIR)" --target install

install-local: configure
	cmake --build "$(BUILD_DIR)" --target install/local

install-strip: configure
	cmake --build "$(BUILD_DIR)" --target install/strip

clean:
	if [ -d "$(BUILD_DIR)" ]; then cmake --build "$(BUILD_DIR)" --target clean; fi

distclean:
	rm -rf "$(BUILD_DIR)"

rebuild: distclean build
