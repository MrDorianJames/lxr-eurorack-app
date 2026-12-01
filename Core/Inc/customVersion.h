/*
 * customVersion.h
 *
 * Revision of the custom firmware (voice presets, new Load/Save menu, ...)
 * on top of Erica Synths' firmware, so it's always clear which build is
 * running, and so the firmware is marked as modified (NOTICE.md, additional
 * term 2):
 *   - the start-up screen's second line: "V1.51 custom r36" (main.c)
 *   - the "Loading voices" screen and Config > nfo: "custom fw r36"
 * The stock version number (FIRMWARE_VERSION) and the update image name are
 * left unchanged, because the bootloader looks for LXRE*.img files.
 */
#ifndef INC_CUSTOMVERSION_H_
#define INC_CUSTOMVERSION_H_

#define CUSTOM_FW_REV		"r36"
#define CUSTOM_FW_REVISION	"custom fw " CUSTOM_FW_REV	/* max 16 characters */

#endif /* INC_CUSTOMVERSION_H_ */
