#ifndef BACKLIGHT_H
#define BACKLIGHT_H

#include <dirent.h>
#include <string.h>
#include <stdlib.h>
#include "display.h"

/**
 * @brief Enumerate available backlight displays
 * 
 * Scans /sys/class/backlight/ for available backlight devices and populates
 * the provided display list with laptop display entries.
 * 
 * @param dlist Pointer to DisplayList structure to populate
 * @return 0 on success, -1 on error, 1 if no displays found
 */
int backlight_get_displays(DisplayList* dlist);

/**
 * @brief Get current brightness value
 * 
 * Reads the current brightness value from the specified backlight device.
 * 
 * @param dev Device name (e.g., "intel_backlight")
 * @return Current brightness value, or -1 on error
 */
int backlight_get_brightness(const char* dev);

/**
 * @brief Set brightness to absolute value
 * 
 * Sets the brightness of the specified backlight device to the given value.
 * The value must be within the range [0, max_brightness].
 * 
 * @param dev Device name (e.g., "intel_backlight")
 * @param val Brightness value to set
 * @return 0 on success, -1 on error
 */
int backlight_set_brightness(const char* dev, int val);

/**
 * @brief Get maximum brightness value
 * 
 * Reads the maximum brightness value supported by the specified backlight device.
 * 
 * @param dev Device name (e.g., "intel_backlight")
 * @return Maximum brightness value, or -1 on error
 */
int backlight_get_max_brightness(const char* dev);

/**
 * @brief Set brightness as percentage
 * 
 * Sets the brightness of the specified backlight device as a percentage
 * of the maximum brightness.
 * 
 * @param dev Device name (e.g., "intel_backlight")
 * @param per Percentage value (0.0 to 100.0)
 * @return 0 on success, -1 on error
 */
int backlight_set_brightness_percent(const char* dev, float per);

/**
 * @brief Construct sysfs path for backlight device
 * 
 * Builds the full sysfs path for a backlight device and optional subset.
 * Used internally for constructing paths like "/sys/class/backlight/device_name/subset".
 * 
 * @param dev Device name (validated for security)
 * @param subset Subset path (e.g., "/brightness", "/max_brightness")
 * @param path Pointer to string pointer for allocated path (NULL to calculate size only)
 * @return Length of constructed path, or 0 on error
 */
size_t backlight_get_specifier(const char* dev, const char* subset, char** path);

#endif // BACKLIGHT_H