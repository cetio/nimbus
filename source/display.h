#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

/**
 * @brief Display capability flags
 * 
 * Bit flags indicating which features a display supports.
 * Multiple capabilities can be combined using bitwise OR.
 */
typedef enum
{
    DISPLAY_CAP_NONE = 0,              /**< No capabilities */
    DISPLAY_CAP_BACKLIGHT = 1 << 0,    /**< Backlight control (laptop displays) */
    DISPLAY_CAP_BRIGHTNESS = 1 << 1,   /**< Brightness control via DDC */
    DISPLAY_CAP_CONTRAST = 1 << 2,      /**< Contrast control */
    DISPLAY_CAP_GAMMA = 1 << 4,         /**< Gamma control */
    DISPLAY_CAP_TEMPERATURE = 1 << 5,  /**< Color temperature control */
    DISPLAY_CAP_DDCCI = 1 << 6,        /**< DDC/CI protocol support */
    DISPLAY_CAP_ALL = 0xFF             /**< All capabilities */
} DisplayCapability;

/**
 * @brief Display type classification
 * 
 * Categorizes displays by their connection type and control method.
 */
typedef enum
{
    DISPLAY_TYPE_UNKNOWN = 0,  /**< Unknown display type */
    DISPLAY_TYPE_LAPTOP,       /**< eDP/internal laptop display */
    DISPLAY_TYPE_EXTERNAL      /**< HDMI/DP/DVI external display */
} DisplayType;

// Forward declaration
typedef struct Display Display;

/**
 * @brief Function pointer for getting brightness values
 * @param display Display to query
 * @param current Pointer to store current brightness
 * @param max Pointer to store maximum brightness
 * @return 0 on success, -1 on error
 */
typedef int (*DisplayGetBrightnessFunc)(const Display* display, uint16_t* current, uint16_t* max);

/**
 * @brief Function pointer for setting brightness to absolute value
 * @param display Display to control
 * @param value Brightness value to set
 * @return 0 on success, -1 on error
 */
typedef int (*DisplaySetBrightnessFunc)(const Display* display, uint16_t value);

/**
 * @brief Function pointer for setting brightness as percentage
 * @param display Display to control
 * @param percent Percentage value (0.0 to 100.0)
 * @return 0 on success, -1 on error
 */
typedef int (*DisplaySetBrightnessPercentFunc)(const Display* display, float percent);

/**
 * @brief Function pointer for getting contrast values
 * @param display Display to query
 * @param current Pointer to store current contrast
 * @param max Pointer to store maximum contrast
 * @return 0 on success, -1 on error
 */
typedef int (*DisplayGetContrastFunc)(const Display* display, uint16_t* current, uint16_t* max);

/**
 * @brief Function pointer for setting contrast to absolute value
 * @param display Display to control
 * @param value Contrast value to set
 * @return 0 on success, -1 on error
 */
typedef int (*DisplaySetContrastFunc)(const Display* display, uint16_t value);

/**
 * @brief Function pointer for getting gamma values
 * @param display Display to query
 * @param current Pointer to store current gamma
 * @param max Pointer to store maximum gamma
 * @return 0 on success, -1 on error
 */
typedef int (*DisplayGetGammaFunc)(const Display* display, uint16_t* current, uint16_t* max);

/**
 * @brief Function pointer for setting gamma to absolute value
 * @param display Display to control
 * @param value Gamma value to set
 * @return 0 on success, -1 on error
 */
typedef int (*DisplaySetGammaFunc)(const Display* display, uint16_t value);

/**
 * @brief Function pointer for getting color temperature values
 * @param display Display to query
 * @param current Pointer to store current temperature
 * @param max Pointer to store maximum temperature
 * @return 0 on success, -1 on error
 */
typedef int (*DisplayGetTemperatureFunc)(const Display* display, uint16_t* current, uint16_t* max);

/**
 * @brief Function pointer for setting color temperature to absolute value
 * @param display Display to control
 * @param value Temperature value to set
 * @return 0 on success, -1 on error
 */
typedef int (*DisplaySetTemperatureFunc)(const Display* display, uint16_t value);

/**
 * @brief Function pointer for getting capabilities string
 * @param display Display to query
 * @param capabilities Pointer to store allocated capabilities string
 * @return 0 on success, -1 on error
 */
typedef int (*DisplayGetCapabilitiesStringFunc)(const Display* display, char** capabilities);

/**
 * @brief Function pointer for parsing display capabilities
 * @param display Display to parse capabilities for
 * @return 0 on success, -1 on error
 */
typedef int (*DisplayParseCapabilitiesFunc)(const Display* display);

/**
 * @brief Display provider structure
 * 
 * Contains function pointers for display control operations. Each provider
 * (DDC, Backlight, etc.) implements these functions to provide a unified
 * interface for different display control methods.
 * 
 * @todo Add support for fallback providers (e.g., software control)
 */
typedef struct
{
    const char* name;                                    /**< Provider name (e.g., "DDC", "Backlight", "DRM") */
    DisplayGetBrightnessFunc get_brightness;             /**< Get brightness function */
    DisplaySetBrightnessFunc set_brightness;             /**< Set brightness function */
    DisplaySetBrightnessPercentFunc set_brightness_percent; /**< Set brightness by percentage */
    DisplayGetContrastFunc get_contrast;                 /**< Get contrast function */
    DisplaySetContrastFunc set_contrast;                 /**< Set contrast function */
    DisplayGetGammaFunc get_gamma;                       /**< Get gamma function */
    DisplaySetGammaFunc set_gamma;                       /**< Set gamma function */
    DisplayGetTemperatureFunc get_temperature;           /**< Get temperature function */
    DisplaySetTemperatureFunc set_temperature;           /**< Set temperature function */
    DisplayGetCapabilitiesStringFunc get_capabilities_string; /**< Get capabilities string */
    DisplayParseCapabilitiesFunc parse_capabilities;     /**< Parse capabilities */
} DisplayProvider;

/**
 * @brief Display structure
 * 
 * Represents a single display device with its identification, capabilities,
 * and control interface. The provider field must be set by the display system
 * to enable control operations.
 */
typedef struct Display
{
    int id;                    /**< Display number (1-based) */
    char* adapter_name;        /**< Unfriendly name (e.g., "HDMI-A-1", "eDP-1") */
    char* device_name;         /**< Friendly name (e.g., "H27T27", "intel_backlight") */
    char* manufacturer;        /**< Manufacturer name */
    int product_code;          /**< Product code */
    DisplayType type;          /**< Display type */
    DisplayCapability caps;    /**< Supported capabilities */
    void* private_data;        /**< Private data for implementation */
    const DisplayProvider* provider; /**< Function pointers for capabilities */
} Display;

/**
 * @brief List of displays
 * 
 * Container for multiple display devices with dynamic allocation.
 */
typedef struct
{
    Display* displays;         /**< Array of display structures */
    size_t count;              /**< Number of displays in the list */
} DisplayList;

/**
 * @brief Initialize display subsystem
 * 
 * Initializes all display subsystems (DDC, backlight, etc.) and prepares
 * for display enumeration and control.
 * 
 * @return 0 on success, -1 on error
 */
int display_init(void);

/**
 * @brief Cleanup display subsystem
 * 
 * Cleans up all display subsystems and releases resources.
 */
void display_cleanup(void);

/**
 * @brief Get all available displays
 * 
 * Enumerates all available displays from all subsystems and populates
 * the provided display list. The list must be freed with display_free_list().
 * 
 * @param list Pointer to DisplayList structure to populate
 * @return 0 on success, -1 on error
 */
int display_get_all(DisplayList* list);

/**
 * @brief Free display list
 * 
 * Releases all memory associated with a display list, including
 * individual display structures and their string fields.
 * 
 * @param list Display list to free
 */
void display_free_list(DisplayList* list);

/**
 * @brief Get display adapter name
 * 
 * @param display Display to query
 * @return Adapter name string, or NULL if not available
 */
const char* display_get_adapter_name(const Display* display);

/**
 * @brief Get display device name
 * 
 * @param display Display to query
 * @return Device name string, or NULL if not available
 */
const char* display_get_device_name(const Display* display);

/**
 * @brief Get display type
 * 
 * @param display Display to query
 * @return Display type classification
 */
DisplayType display_get_type(const Display* display);

/**
 * @brief Get display capabilities
 * 
 * @param display Display to query
 * @return Bit flags indicating supported capabilities
 */
DisplayCapability display_get_capabilities(const Display* display);

/**
 * @brief Check if display has specific capability
 * 
 * @param display Display to check
 * @param cap Capability to test for
 * @return true if display supports the capability, false otherwise
 */
bool display_has_capability(const Display* display, DisplayCapability cap);

/**
 * @brief Check if display has backlight control
 * 
 * @param display Display to check
 * @return true if display supports backlight control
 */
bool display_has_backlight(const Display* display);

/**
 * @brief Check if display has brightness control
 * 
 * @param display Display to check
 * @return true if display supports brightness control
 */
bool display_has_brightness(const Display* display);

/**
 * @brief Check if display has contrast control
 * 
 * @param display Display to check
 * @return true if display supports contrast control
 */
bool display_has_contrast(const Display* display);

/**
 * @brief Check if display has gamma control
 * 
 * @param display Display to check
 * @return true if display supports gamma control
 */
bool display_has_gamma(const Display* display);

/**
 * @brief Check if display has color temperature control
 * 
 * @param display Display to check
 * @return true if display supports temperature control
 */
bool display_has_temperature(const Display* display);

/**
 * @brief Check if display has DDC/CI support
 * 
 * @param display Display to check
 * @return true if display supports DDC/CI protocol
 */
bool display_has_ddcci(const Display* display);

/**
 * @brief Get display brightness values
 * 
 * @param display Display to query
 * @param current Pointer to store current brightness
 * @param max Pointer to store maximum brightness
 * @return 0 on success, -1 on error
 */
int display_get_brightness(const Display* display, uint16_t* current, uint16_t* max);

/**
 * @brief Set display brightness to absolute value
 * 
 * @param display Display to control
 * @param value Brightness value to set
 * @return 0 on success, -1 on error
 */
int display_set_brightness(const Display* display, uint16_t value);

/**
 * @brief Set display brightness as percentage
 * 
 * @param display Display to control
 * @param percent Percentage value (0.0 to 100.0)
 * @return 0 on success, -1 on error
 */
int display_set_brightness_percent(const Display* display, float percent);

/**
 * @brief Get display contrast values
 * 
 * @param display Display to query
 * @param current Pointer to store current contrast
 * @param max Pointer to store maximum contrast
 * @return 0 on success, -1 on error
 */
int display_get_contrast(const Display* display, uint16_t* current, uint16_t* max);

/**
 * @brief Set display contrast to absolute value
 * 
 * @param display Display to control
 * @param value Contrast value to set
 * @return 0 on success, -1 on error
 */
int display_set_contrast(const Display* display, uint16_t value);

/**
 * @brief Get display gamma values
 * 
 * @param display Display to query
 * @param current Pointer to store current gamma
 * @param max Pointer to store maximum gamma
 * @return 0 on success, -1 on error
 */
int display_get_gamma(const Display* display, uint16_t* current, uint16_t* max);

/**
 * @brief Set display gamma to absolute value
 * 
 * @param display Display to control
 * @param value Gamma value to set
 * @return 0 on success, -1 on error
 */
int display_set_gamma(const Display* display, uint16_t value);

/**
 * @brief Get display color temperature values
 * 
 * @param display Display to query
 * @param current Pointer to store current temperature
 * @param max Pointer to store maximum temperature
 * @return 0 on success, -1 on error
 */
int display_get_temperature(const Display* display, uint16_t* current, uint16_t* max);

/**
 * @brief Set display color temperature to absolute value
 * 
 * @param display Display to control
 * @param value Temperature value to set
 * @return 0 on success, -1 on error
 */
int display_set_temperature(const Display* display, uint16_t value);


/**
 * @brief Get display capabilities string
 * 
 * @param display Display to query
 * @param capabilities Pointer to store allocated capabilities string
 * @return 0 on success, -1 on error
 */
int display_get_capabilities_string(const Display* display, char** capabilities);

/**
 * @brief Parse display capabilities
 * 
 * @param display Display to parse capabilities for
 * @return 0 on success, -1 on error
 */
int display_parse_capabilities(const Display* display);

/**
 * @brief Print display information
 * 
 * Prints basic information about a display to stdout.
 * 
 * @param display Display to print information for
 */
void display_print_info(const Display* display);

/**
 * @brief Print display capabilities
 * 
 * Prints detailed capabilities information for a display to stdout.
 * 
 * @param display Display to print capabilities for
 */
void display_print_capabilities(const Display* display);

/**
 * @brief Convert capability to string
 * 
 * @param cap Capability to convert
 * @return String representation of capability
 */
const char* display_capability_to_string(DisplayCapability cap);

/**
 * @brief Convert display type to string
 * 
 * @param type Display type to convert
 * @return String representation of display type
 */
const char* display_type_to_string(DisplayType type);

/**
 * @brief Get DDC provider
 * 
 * @return Pointer to DDC display provider
 */
const DisplayProvider* display_get_ddc_provider(void);

/**
 * @brief Get backlight provider
 * 
 * @return Pointer to backlight display provider
 */
const DisplayProvider* display_get_backlight_provider(void);

#endif // DISPLAY_H