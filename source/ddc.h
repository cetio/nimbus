#ifndef DDC_H
#define DDC_H

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "display.h"

#include <ddcutil_macros.h>
#include <ddcutil_c_api.h>

/**
 * @brief Initialize DDC subsystem
 * 
 * Initializes the DDC/CI subsystem using the ddca library. Must be called
 * before any other DDC functions.
 * 
 * @return 0 on success, negative DDCA status on error
 */
int ddc_init(void);

/**
 * @brief Cleanup DDC subsystem
 * 
 * Cleans up the DDC/CI subsystem and releases resources.
 */
void ddc_fini(void);

/**
 * @brief Enumerate DDC-capable displays
 * 
 * Discovers and enumerates all DDC/CI-capable displays connected to the system.
 * Populates the provided display list with external display entries.
 * 
 * @param dlist Pointer to DisplayList structure to populate
 * @return 0 on success, negative DDCA status on error, 1 if no displays found
 */
int ddc_get_displays(DisplayList* dlist);

/**
 * @brief Set VCP feature value
 * 
 * Sets a VCP (Video Control Protocol) feature to the specified value on the
 * given display. Common VCP codes include brightness (0x10), contrast (0x12),
 * and color temperature (0x0C).
 * 
 * @param no Display number (1-based)
 * @param code VCP feature code (e.g., 0x10 for brightness)
 * @param val Value to set
 * @return 0 on success, negative DDCA status on error
 */
int ddc_set_vcp(int no, uint16_t code, uint16_t val);

/**
 * @brief Get VCP feature value
 * 
 * Retrieves the current and maximum values for a VCP feature from the
 * specified display.
 * 
 * @param no Display number (1-based)
 * @param code VCP feature code (e.g., 0x10 for brightness)
 * @param cur Pointer to store current value
 * @param max Pointer to store maximum value
 * @return 0 on success, negative DDCA status on error
 */
int ddc_get_vcp(int no, uint16_t code, uint16_t* cur, uint16_t* max);


/**
 * @brief Get display capabilities string
 * 
 * Retrieves the raw capabilities string from a DDC/CI display. This string
 * contains information about supported features and their ranges.
 * 
 * @param no Display number (1-based)
 * @return Allocated capabilities string (caller must free), or NULL on error
 */
char* ddc_get_capabilities_string(int no);

/**
 * @brief Parse capabilities string
 * 
 * Parses a DDC/CI capabilities string into a structured format for easier
 * processing and feature detection.
 * 
 * @param str Raw capabilities string from display
 * @return Parsed capabilities structure (caller must free with ddc_free_capabilities), or NULL on error
 */
DDCA_Capabilities* ddc_parse_capabilities_string(const char* str);

/**
 * @brief Report display capabilities
 * 
 * Prints a human-readable report of display capabilities to stdout.
 * 
 * @param capabilities Parsed capabilities structure
 */
void ddc_report_capabilities(DDCA_Capabilities* capabilities);

/**
 * @brief Free capabilities structure
 * 
 * Releases memory allocated for a parsed capabilities structure.
 * 
 * @param capabilities Capabilities structure to free
 */
void ddc_free_capabilities(DDCA_Capabilities* capabilities);

/**
 * @brief Get and display capabilities report
 * 
 * Convenience function that retrieves, parses, and displays capabilities
 * for a specific display in a single operation.
 * 
 * @param no Display number (1-based)
 * @return 0 on success, negative DDCA status on error
 */
int ddc_get_and_report_capabilities(int no);

#endif // DDC_H
