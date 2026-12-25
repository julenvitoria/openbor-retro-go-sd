/*
 * Load /cores/openbor.ro into the QSPI flash cache and turn the words that
 * point into it (linked at the sentinel, 0xDE00....) into real addresses.
 *
 * Adapted from sylverb's Neo Geo core, src/porting/neo_flash_ro.c in
 * https://github.com/sylverb/gngeo-retro-go-sd (see THIRD-PARTY-NOTICES.txt).
 * Changed here: the sentinel, the pass over the ITCM code, the file and names.
 *
 * Kept in its own TU so gnw_main.o is included in the rewrite walk —
 * otherwise veneer literals for flash functions stay at the sentinel.
 */
#include <stdint.h>
#include <stdio.h>

#include "odroid_overlay.h"


#ifndef HOST_BUILD
#include "gw_core_bridge.h"
#endif

#include "gnw_flash_ro.h"

#ifndef HOST_BUILD
#include "gw_firmware_abi.h"
/* the bridge's trampoline (gw_core_bridge.c), declared in no SDK header */
uint8_t *odroid_overlay_cache_file_in_flash_relocate(const char *file_path, uint32_t *file_size_p,
                                                     bool byte_swap, gw_flash_relocate_cb_t relocate_cb);
#endif

#ifndef HOST_BUILD
extern uint32_t __RAM_EMU_START__;
extern uint32_t __CORE_BSS_END__;
extern uint32_t __ob_flash_start__;
extern uint32_t __ob_flash_end__;
extern uint32_t _OB_FLASH_RO_CODE_START;
extern uint32_t _OB_FLASH_RO_CODE_END;
extern uint32_t __CORE_ITCM_CODE_START__;
extern uint32_t __CORE_ITCM_CODE_END__;

static int ob_rebase_cafe_word(uint32_t *word, uint32_t cafe_base, uint32_t cafe_size,
                                int32_t offset)
{
    uint32_t value = *word;
    uint32_t bare = value & ~1u;
    if (bare >= cafe_base && bare < cafe_base + cafe_size) {
        *word = (bare + (uint32_t)offset) | (value & 1u);
        return 1;
    }
    return 0;
}

static void ob_flash_relocate_cb(uint8_t *buffer, uint32_t length, uint32_t offset_in_file,
                                  uint8_t *file_address, uint32_t file_size)
{
    uint32_t cafe_base = (uint32_t)(uintptr_t)&__ob_flash_start__;
    uint32_t cafe_size = (uint32_t)(uintptr_t)&__ob_flash_end__ - cafe_base;
    int32_t offset = (int32_t)((uint32_t)(uintptr_t)file_address - cafe_base);
    uint32_t *p = (uint32_t *)buffer;
    uint32_t n = length / 4;
    uint32_t i;

    (void)offset_in_file;
    (void)file_size;
    for (i = 0; i < n; i++) {
        ob_rebase_cafe_word(&p[i], cafe_base, cafe_size, offset);
        if ((i & 0xffu) == 0)
            wdog_refresh();
    }
}

/* for a probe: where the cold code (openbor.ro) sits in flash, so a PC
   sampled on the console maps back to the ELF (PC - ob_ro_flash + the sentinel (0xDE000000)) */
volatile uint32_t ob_ro_flash;

static void ob_patch_ram_to_flash(uint8_t *flash, uint32_t flash_len)
{
    uint32_t *ptr = (uint32_t *)&__RAM_EMU_START__;
    uint32_t *end = (uint32_t *)&__CORE_BSS_END__;
    uint32_t cafe_base = (uint32_t)(uintptr_t)&__ob_flash_start__;
    int32_t offset = (int32_t)((uint32_t)(uintptr_t)flash - cafe_base);
    uint32_t *skip0 = (uint32_t *)&_OB_FLASH_RO_CODE_START;
    uint32_t *skip1 = (uint32_t *)&_OB_FLASH_RO_CODE_END;

    printf("openbor: flash cold @ %p len=%lu cafe=0x%08lx off=0x%08lx\n",
           (void *)flash, (unsigned long)flash_len,
           (unsigned long)cafe_base, (unsigned long)(uint32_t)offset);
    ob_ro_flash = (uint32_t)(uintptr_t)flash;

    while (ptr < end) {
        if (ptr < skip0 || ptr > skip1) {
            if (ob_rebase_cafe_word(ptr, cafe_base, flash_len, offset))
                wdog_refresh();
        }
        ptr++;
        if (((uintptr_t)ptr & 0x3ffu) == 0)
            wdog_refresh();
    }

    /* ITCM: copied by the firmware before this ran; its veneers to code in
       the blob still hold sentinel addresses */
    for (ptr = (uint32_t *)&__CORE_ITCM_CODE_START__; ptr < (uint32_t *)&__CORE_ITCM_CODE_END__; ptr++)
        ob_rebase_cafe_word(ptr, cafe_base, flash_len, offset);
    __asm__ volatile("dsb\n\tisb" ::: "memory");
}

static uint32_t s_ob_ro_size;

uint32_t ob_flash_ro_size(void)
{
    return s_ob_ro_size;
}

int ob_load_flash_cold(void)
{
    uint32_t len = 0;
    uint8_t *p;

    s_ob_ro_size = 0;
    p = odroid_overlay_cache_file_in_flash_relocate(
        OB_FLASH_RO_PATH, &len, false, ob_flash_relocate_cb);
    if (!p || len == 0) {
        printf("openbor: missing %s\n", OB_FLASH_RO_PATH);
        return 0;
    }
    s_ob_ro_size = len;
    ob_patch_ram_to_flash(p, len);
    return 1;
}
#else
uint32_t ob_flash_ro_size(void)
{
    return 0;
}

int ob_load_flash_cold(void)
{
    return 1;
}
#endif
