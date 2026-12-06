# Buildroot applies BR2_TARGET_OPTIMIZATION through its compiler wrapper, but
# GCC builds libstdc++/libgomp with xgcc directly. Propagate the same C906 flags
# there too; otherwise those runtime libraries still contain fence.tso.
GCC_COMMON_TARGET_CFLAGS += $(call qstrip,$(BR2_TARGET_OPTIMIZATION))
GCC_COMMON_TARGET_CXXFLAGS += $(call qstrip,$(BR2_TARGET_OPTIMIZATION))

# The boot initramfs carries fsck.f2fs with no /lib: link it fully static,
# with libf2fs and the C library and nothing else. fsck takes no UUID calls
# (only mkfs.f2fs does) and LZ4 only for sload compression, so libuuid, which
# util-linux still builds as a dependency, is left out of the link.
# The SDK also supplies shared libblkid for exfatprogs. Only mkfs.f2fs uses it.
F2FS_TOOLS_CONF_OPTS += --disable-shared --enable-static --without-blkid
F2FS_TOOLS_CONF_ENV += ac_cv_lib_uuid_uuid_clear=no
F2FS_TOOLS_MAKE_OPTS += LDFLAGS="$(TARGET_LDFLAGS) -all-static"
