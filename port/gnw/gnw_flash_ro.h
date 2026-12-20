#ifndef OB_FLASH_RO_H
#define OB_FLASH_RO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* SD path of the cold .text/.rodata sidecar (next to openbor.bin). */
#define OB_FLASH_RO_PATH "/cores/openbor.ro"

/* Map openbor.ro into QSPI and patch RAM_EMU absolute sentinel pointers.
 * Returns 0 on failure (missing file). Host: no-op success. */
int ob_load_flash_cold(void);

/* Size of the mapped openbor.ro blob (0 before load / on host). */
uint32_t ob_flash_ro_size(void);

#ifdef __cplusplus
}
#endif

#endif
