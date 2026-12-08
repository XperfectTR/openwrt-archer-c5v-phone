include $(TOPDIR)/rules.mk

PKG_NAME:=c5v-fxs
PKG_RELEASE:=1
PKG_LICENSE:=GPL-2.0-only

include $(INCLUDE_DIR)/kernel.mk
include $(INCLUDE_DIR)/package.mk

define KernelPackage/c5v-fxs
  SUBMENU:=Voice over IP
  TITLE:=TP-Link Archer C5v FXS (Le9642 over EcoNet ZSI)
  DEPENDS:=@TARGET_econet_en751221
  FILES:=$(PKG_BUILD_DIR)/c5v-fxs.ko
  AUTOLOAD:=$(call AutoLoad,95,c5v-fxs)
endef

define KernelPackage/c5v-fxs/description
  Minimal FXS driver for the Archer C5v: SLIC bring-up from a per-device
  init blob (/lib/firmware/c5v-fxs.bin), hook detection and line states
  via sysfs (/sys/devices/platform/c5v-fxs/).
endef

define Build/Compile
	$(KERNEL_MAKE) M=$(PKG_BUILD_DIR) modules
endef

$(eval $(call KernelPackage,c5v-fxs))
