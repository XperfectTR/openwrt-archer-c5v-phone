include $(TOPDIR)/rules.mk

PKG_NAME:=luci-app-c5v-phone
PKG_RELEASE:=3
PKG_BUILD_DEPENDS:=luci-base/host
PKG_LICENSE:=Apache-2.0

include $(INCLUDE_DIR)/package.mk

define Package/luci-app-c5v-phone
  SECTION:=luci
  CATEGORY:=LuCI
  SUBMENU:=3. Applications
  TITLE:=LuCI page for the Archer C5v analog phone (SIP account)
  DEPENDS:=+luci-base +c5v-phone
  PKGARCH:=all
endef

define Build/Compile
	for f in ./po/*/c5v-phone.po; do \
		l=$$$$(basename $$$$(dirname $$$$f)); \
		$(STAGING_DIR_HOSTPKG)/bin/po2lmo $$$$f $(PKG_BUILD_DIR)/c5v-phone.$$$$l.lmo || exit 1; \
	done
endef

define Package/luci-app-c5v-phone/install
	$(INSTALL_DIR) $(1)/usr/share/luci/menu.d $(1)/usr/share/rpcd/acl.d \
		$(1)/www/luci-static/resources/view
	$(INSTALL_DATA) ./root/usr/share/luci/menu.d/luci-app-c5v-phone.json $(1)/usr/share/luci/menu.d/
	$(INSTALL_DATA) ./root/usr/share/rpcd/acl.d/luci-app-c5v-phone.json $(1)/usr/share/rpcd/acl.d/
	$(INSTALL_DATA) ./htdocs/luci-static/resources/view/c5v-phone.js $(1)/www/luci-static/resources/view/
	$(INSTALL_DIR) $(1)/usr/lib/lua/luci/i18n
	$(INSTALL_DATA) $(PKG_BUILD_DIR)/*.lmo $(1)/usr/lib/lua/luci/i18n/
endef

define Package/luci-app-c5v-phone/postinst
#!/bin/sh
[ -n "$${IPKG_INSTROOT}" ] || { rm -rf /tmp/luci-indexcache* /tmp/luci-modulecache 2>/dev/null; /etc/init.d/rpcd restart; }
exit 0
endef

$(eval $(call BuildPackage,luci-app-c5v-phone))
