include $(TOPDIR)/rules.mk

PKG_NAME:=baresip-mod-c5vfxs
PKG_RELEASE:=4
PKG_LICENSE:=BSD-3-Clause

include $(INCLUDE_DIR)/package.mk

define Package/c5v-phone
  SECTION:=net
  CATEGORY:=Network
  SUBMENU:=Telephony
  TITLE:=SIP phone on the Archer C5v analog port (baresip)
  DEPENDS:=@TARGET_econet_en751221 +baresip +baresip-mod-g711 +kmod-c5v-fxs
endef

define Package/c5v-phone/description
  baresip module that turns the analog phone port into a SIP phone
  (dial tone, DTMF dialing, ringing, answer/hang-up), plus UCI config
  /etc/config/c5v-phone and an init script.
endef

define Package/c5v-phone/conffiles
/etc/config/c5v-phone
endef

define Build/Compile
	$(TARGET_CC) $(TARGET_CFLAGS) $(TARGET_CPPFLAGS) -D_GNU_SOURCE -fPIC -shared \
		-I$(STAGING_DIR)/usr/include/re \
		-o $(PKG_BUILD_DIR)/c5vfxs.so ./src/c5vfxs.c $(TARGET_LDFLAGS) -lm
endef

define Package/c5v-phone/install
	$(INSTALL_DIR) $(1)/usr/lib/baresip/modules $(1)/etc/config $(1)/etc/init.d \
		$(1)/lib/upgrade/keep.d
	$(INSTALL_DATA) $(PKG_BUILD_DIR)/c5vfxs.so $(1)/usr/lib/baresip/modules/
	$(INSTALL_CONF) ./files/c5v-phone.config $(1)/etc/config/c5v-phone
	$(INSTALL_BIN) ./files/c5v-phone.init $(1)/etc/init.d/c5v-phone
	# The device-specific SLIC init blob is not part of the image:
	# keep it across sysupgrade.
	echo /lib/firmware/c5v-fxs.bin > $(1)/lib/upgrade/keep.d/c5v-phone
endef

$(eval $(call BuildPackage,c5v-phone))
