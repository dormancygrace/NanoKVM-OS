include core/arch/arm/cpu/cortex-armv8-0.mk
arm64-platform-cflags += -mtune=ax630c

$(call force,CFG_ARM64_core,y)
$(call force,CFG_TEE_CORE_NB_CORE,2)
$(call force,CFG_WITH_ARM_TRUSTED_FW,y)
$(call force,CFG_SECURE_TIME_SOURCE_CNTPCT,y)
$(call force,CFG_WITH_PAGER,n)
$(call force,CFG_CORE_RESERVED_SHM,y)
$(call force,CFG_CORE_DYN_SHM,n)
$(call force,CFG_TZDRAM_START,0x44200000)
$(call force,CFG_TZDRAM_SIZE,0x01e00000)
$(call force,CFG_SHMEM_START,0x46000000)
$(call force,CFG_SHMEM_SIZE,0x00200000)

# This payload initializes hardware only. No TA loader or REE storage.
$(call force,CFG_WITH_USER_TA,n)
$(call force,CFG_REE_FS,n)
$(call force,CFG_REE_FS_TA,n)
$(call force,CFG_TEE_CORE_DEBUG,n)
$(call force,CFG_8250_UART,y)
