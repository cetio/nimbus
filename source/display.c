#include "display.h"
#include "ddc.h"
#include "backlight.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

// Forward declaration
static int merge_display_lists(DisplayList* ddc_list, DisplayList* backlight_list, DisplayList* result);

// VCP code lookup table
static const uint16_t vcp_codes[] = {
    [0] = 0x10, // brightness
    [1] = 0x12, // contrast  
    [2] = 0x72, // gamma
    [3] = 0x0C  // temperature
};

// Generic DDC provider functions
static int ddc_provider_get_vcp(const Display* display, int feature, uint16_t* current, uint16_t* max)
{
    if (!display || !current || !max || feature < 0 || feature >= 4)
        return -1;
    return ddc_get_vcp(display->id, vcp_codes[feature], current, max);
}

static int ddc_provider_set_vcp(const Display* display, int feature, uint16_t value)
{
    if (!display || feature < 0 || feature >= 4)
        return -1;
    return ddc_set_vcp(display->id, vcp_codes[feature], value);
}

static int ddc_provider_set_vcp_percent(const Display* display, int feature, float percent)
{
    if (!display || percent < 0.0f || percent > 100.0f)
        return -1;
    
    uint16_t current, max;
    if (ddc_provider_get_vcp(display, feature, &current, &max) < 0)
        return -1;
    
    uint16_t new_value = (uint16_t)((float)max * (percent / 100.0f));
    return ddc_provider_set_vcp(display, feature, new_value);
}

// Specific provider functions using generic ones
static int ddc_provider_get_brightness(const Display* display, uint16_t* current, uint16_t* max)
    { return ddc_provider_get_vcp(display, 0, current, max); }
static int ddc_provider_set_brightness(const Display* display, uint16_t value)
    { return ddc_provider_set_vcp(display, 0, value); }
static int ddc_provider_set_brightness_percent(const Display* display, float percent)
    { return ddc_provider_set_vcp_percent(display, 0, percent); }

static int ddc_provider_get_contrast(const Display* display, uint16_t* current, uint16_t* max)
    { return ddc_provider_get_vcp(display, 1, current, max); }
static int ddc_provider_set_contrast(const Display* display, uint16_t value)
    { return ddc_provider_set_vcp(display, 1, value); }

static int ddc_provider_get_gamma(const Display* display, uint16_t* current, uint16_t* max)
    { return ddc_provider_get_vcp(display, 2, current, max); }
static int ddc_provider_set_gamma(const Display* display, uint16_t value)
    { return ddc_provider_set_vcp(display, 2, value); }

static int ddc_provider_get_temperature(const Display* display, uint16_t* current, uint16_t* max)
    { return ddc_provider_get_vcp(display, 3, current, max); }
static int ddc_provider_set_temperature(const Display* display, uint16_t value)
    { return ddc_provider_set_vcp(display, 3, value); }


static int ddc_provider_get_capabilities_string(const Display* display, char** capabilities)
{
    if (!display || !capabilities)
        return -1;
    
    *capabilities = ddc_get_capabilities_string(display->id);
    return *capabilities ? 0 : -1;
}

static int ddc_provider_parse_capabilities(const Display* display)
{
    if (!display)
        return -1;
    
    char* str = ddc_get_capabilities_string(display->id);
    if (!str)
        return -1;
    
    DDCA_Capabilities* parsed = ddc_parse_capabilities_string(str);
    if (!parsed)
    {
        free(str);
        return -1;
    }
    
    // TODO: Parse capabilities to update display capabilities directly
    ddc_free_capabilities(parsed);
    free(str);
    return 0;
}

// Backlight provider function implementations
static int backlight_provider_get_brightness(const Display* display, uint16_t* current, uint16_t* max)
{
    if (!display || !current || !max)
        return -1;
    
    int cur = backlight_get_brightness(display->device_name);
    int max_val = backlight_get_max_brightness(display->device_name);
    
    if (cur < 0 || max_val < 0)
        return -1;
    
    *current = (uint16_t)cur;
    *max = (uint16_t)max_val;
    return 0;
}

static int backlight_provider_set_brightness(const Display* display, uint16_t value)
{
    return display ? backlight_set_brightness(display->device_name, (int)value) : -1;
}

static int backlight_provider_set_brightness_percent(const Display* display, float percent)
{
    return (display && percent >= 0.0f && percent <= 100.0f) ? 
           backlight_set_brightness_percent(display->device_name, percent) : -1;
}

// Backlight displays don't support other features - use generic stub
#define BACKLIGHT_STUB_GET(name) \
static int backlight_provider_get_##name(const Display* display, uint16_t* current, uint16_t* max) \
{ (void)display; (void)current; (void)max; return -1; }

#define BACKLIGHT_STUB_SET(name, type) \
static int backlight_provider_set_##name(const Display* display, type value) \
{ (void)display; (void)value; return -1; }

BACKLIGHT_STUB_GET(contrast)
BACKLIGHT_STUB_SET(contrast, uint16_t)
BACKLIGHT_STUB_GET(gamma)
BACKLIGHT_STUB_SET(gamma, uint16_t)
BACKLIGHT_STUB_GET(temperature)
BACKLIGHT_STUB_SET(temperature, uint16_t)

static int backlight_provider_get_capabilities_string(const Display* display, char** capabilities)
{
    (void)display;
    (void)capabilities;
    // Backlight displays don't have DDC capabilities
    return -1;
}

static int backlight_provider_parse_capabilities(const Display* display)
{
    (void)display;
    // Backlight displays don't have DDC capabilities
    return -1;
}

// Provider definitions
static const DisplayProvider ddc_provider = {
    .name = "DDC",
    .get_brightness = ddc_provider_get_brightness,
    .set_brightness = ddc_provider_set_brightness,
    .set_brightness_percent = ddc_provider_set_brightness_percent,
    .get_contrast = ddc_provider_get_contrast,
    .set_contrast = ddc_provider_set_contrast,
    .get_gamma = ddc_provider_get_gamma,
    .set_gamma = ddc_provider_set_gamma,
    .get_temperature = ddc_provider_get_temperature,
    .set_temperature = ddc_provider_set_temperature,
    .get_capabilities_string = ddc_provider_get_capabilities_string,
    .parse_capabilities = ddc_provider_parse_capabilities
};

static const DisplayProvider backlight_provider = {
    .name = "Backlight",
    .get_brightness = backlight_provider_get_brightness,
    .set_brightness = backlight_provider_set_brightness,
    .set_brightness_percent = backlight_provider_set_brightness_percent,
    .get_contrast = backlight_provider_get_contrast,
    .set_contrast = backlight_provider_set_contrast,
    .get_gamma = backlight_provider_get_gamma,
    .set_gamma = backlight_provider_set_gamma,
    .get_temperature = backlight_provider_get_temperature,
    .set_temperature = backlight_provider_set_temperature,
    .get_capabilities_string = backlight_provider_get_capabilities_string,
    .parse_capabilities = backlight_provider_parse_capabilities
};

// Provider getter functions
const DisplayProvider* display_get_ddc_provider(void)
{
    return &ddc_provider;
}

const DisplayProvider* display_get_backlight_provider(void)
{
    return &backlight_provider;
}

// Core display management functions
int display_init(void)
{
    return ddc_init();
}

void display_cleanup(void)
{
    ddc_fini();
}

int display_get_all(DisplayList* list)
{
    if (!list)
        return -1;
    
    // Initialize result list
    list->displays = NULL;
    list->count = 0;
    
    // Get DDC displays
    DisplayList ddc_list = {0};
    if (ddc_get_displays(&ddc_list) < 0)
        return backlight_get_displays(list);

    // Get backlight displays
    DisplayList backlight_list = {0};
    backlight_get_displays(&backlight_list);
    
    // Merge the lists
    int rc = merge_display_lists(&ddc_list, &backlight_list, list);
    
    // Clean up temporary lists
    if (ddc_list.displays)
        free(ddc_list.displays);

    if (backlight_list.displays)
        free(backlight_list.displays);
    
    return rc;
}

void display_free_list(DisplayList* list)
{
    if (!list || !list->displays)
        return;
    
    for (size_t i = 0; i < list->count; i++)
    {
        Display* disp = &list->displays[i];
        if (disp->adapter_name) free(disp->adapter_name);
        if (disp->device_name) free(disp->device_name);
        if (disp->manufacturer) free(disp->manufacturer);
        if (disp->private_data) free(disp->private_data);
    }
    
    free(list->displays);
    list->displays = NULL;
    list->count = 0;
}

// Display information functions
const char* display_get_adapter_name(const Display* display)
{
    return display ? display->adapter_name : NULL;
}

const char* display_get_device_name(const Display* display)
{
    return display ? display->device_name : NULL;
}

DisplayType display_get_type(const Display* display)
{
    return display ? display->type : DISPLAY_TYPE_UNKNOWN;
}

DisplayCapability display_get_capabilities(const Display* display)
{
    return display ? display->caps : DISPLAY_CAP_NONE;
}

// Capability checking functions
bool display_has_capability(const Display* display, DisplayCapability cap)
{
    return display && (display->caps & cap) != 0;
}

bool display_has_backlight(const Display* display)
    { return display_has_capability(display, DISPLAY_CAP_BACKLIGHT); }
bool display_has_brightness(const Display* display)
    { return display_has_capability(display, DISPLAY_CAP_BRIGHTNESS); }
bool display_has_contrast(const Display* display)
    { return display_has_capability(display, DISPLAY_CAP_CONTRAST); }
bool display_has_gamma(const Display* display)
    { return display_has_capability(display, DISPLAY_CAP_GAMMA); }
bool display_has_temperature(const Display* display)
    { return display_has_capability(display, DISPLAY_CAP_TEMPERATURE); }
bool display_has_ddcci(const Display* display)
    { return display_has_capability(display, DISPLAY_CAP_DDCCI); }

// Brightness control functions
int display_get_brightness(const Display* display, uint16_t* current, uint16_t* max)
{
    if (!display || !current || !max || !display->provider)
        return -1;
    return display->provider->get_brightness(display, current, max);
}

int display_set_brightness(const Display* display, uint16_t value)
{
    if (!display || !display->provider)
        return -1;
    return display->provider->set_brightness(display, value);
}

int display_set_brightness_percent(const Display* display, float percent)
{
    if (!display || percent < 0.0f || percent > 100.0f || !display->provider)
        return -1;
    return display->provider->set_brightness_percent(display, percent);
}

// Contrast control functions
int display_get_contrast(const Display* display, uint16_t* current, uint16_t* max)
{
    if (!display || !current || !max || !display->provider)
        return -1;
    return display->provider->get_contrast(display, current, max);
}

int display_set_contrast(const Display* display, uint16_t value)
{
    if (!display || !display->provider)
        return -1;
    return display->provider->set_contrast(display, value);
}

// Gamma control functions
int display_get_gamma(const Display* display, uint16_t* current, uint16_t* max)
{
    if (!display || !current || !max || !display->provider)
        return -1;
    return display->provider->get_gamma(display, current, max);
}

int display_set_gamma(const Display* display, uint16_t value)
{
    if (!display || !display->provider)
        return -1;
    return display->provider->set_gamma(display, value);
}

// Temperature control functions
int display_get_temperature(const Display* display, uint16_t* current, uint16_t* max)
{
    if (!display || !current || !max || !display->provider)
        return -1;
    return display->provider->get_temperature(display, current, max);
}

int display_set_temperature(const Display* display, uint16_t value)
{
    if (!display || !display->provider)
        return -1;
    return display->provider->set_temperature(display, value);
}


// Capabilities reporting
int display_get_capabilities_string(const Display* display, char** capabilities)
{
    if (!display || !capabilities || !display->provider)
        return -1;
    return display->provider->get_capabilities_string(display, capabilities);
}

int display_parse_capabilities(const Display* display)
{
    if (!display || !display->provider)
        return -1;
    return display->provider->parse_capabilities(display);
}

void display_print_info(const Display* display)
{
    if (!display)
        return;
    
    printf("Display %d: %s (%s)\n", 
           display->id,
           display->device_name ? display->device_name : "Unknown",
           display->adapter_name ? display->adapter_name : "Unknown");
    
    if (display->manufacturer)
        printf("  Manufacturer: %s\n", display->manufacturer);
    
    if (display->product_code > 0)
        printf("  Product Code: %d\n", display->product_code);
    
    printf("  Type: %s\n", display_type_to_string(display->type));
    printf("  Capabilities: ");
    
    bool first = true;
    for (int i = 0; i < 8; i++)
    {
        DisplayCapability cap = 1 << i;
        if (display_has_capability(display, cap))
        {
            if (!first) printf(", ");
            printf("%s", display_capability_to_string(cap));
            first = false;
        }
    }
    printf("\n");
}

void display_print_capabilities(const Display* display)
{
    if (!display)
        return;
    
    printf("=== Capabilities for Display %d ===\n", display->id);
    
    if (display_has_ddcci(display))
        ddc_get_and_report_capabilities(display->id);
    else
        printf("No DDC/CI capabilities available for this display.\n");
}

// Utility functions
const char* display_capability_to_string(DisplayCapability cap)
{
    switch (cap)
    {
        case DISPLAY_CAP_BACKLIGHT: return "Backlight";
        case DISPLAY_CAP_BRIGHTNESS: return "Brightness";
        case DISPLAY_CAP_CONTRAST: return "Contrast";
        case DISPLAY_CAP_GAMMA: return "Gamma";
        case DISPLAY_CAP_TEMPERATURE: return "Temperature";
        case DISPLAY_CAP_DDCCI: return "DDC/CI";
        default: return "Unknown";
    }
}

const char* display_type_to_string(DisplayType type)
{
    switch (type)
    {
        case DISPLAY_TYPE_LAPTOP: return "Laptop";
        case DISPLAY_TYPE_EXTERNAL: return "External";
        default: return "Unknown";
    }
}

// Private helper functions

static int merge_display_lists(DisplayList* ddc_list, DisplayList* backlight_list, DisplayList* result)
{
    if (!ddc_list || !result)
        return -1;
    
    size_t total_count = ddc_list->count;
    if (backlight_list)
        total_count += backlight_list->count;
    
    if (total_count == 0)
        return 0;
    
    result->displays = calloc(total_count, sizeof(Display));
    if (!result->displays)
        return -1;
    
    size_t idx = 0;
    
    // Add DDC displays
    for (size_t i = 0; i < ddc_list->count; i++)
    {
        Display* src = &ddc_list->displays[i];
        Display* dst = &result->displays[idx];
        
        dst->id = src->id;
        dst->adapter_name = src->adapter_name ? strdup(src->adapter_name) : NULL;
        dst->device_name = src->device_name ? strdup(src->device_name) : NULL;
        dst->manufacturer = src->manufacturer ? strdup(src->manufacturer) : NULL;
        dst->product_code = src->product_code;
        dst->type = src->type;  // Use the type already detected
        dst->caps = src->caps;  // Use the capabilities already detected
        dst->private_data = NULL;
        dst->provider = &ddc_provider;  // Assign DDC provider
        
        idx++;
    }
    
    // Add backlight displays (avoid duplicates)
    if (backlight_list)
    {
        for (size_t i = 0; i < backlight_list->count; i++)
        {
            Display* src = &backlight_list->displays[i];
            
            // Check if this backlight display is already in the list
            bool duplicate = false;
            for (size_t j = 0; j < idx; j++)
            {
                if (strcmp(result->displays[j].device_name, src->device_name) == 0)
                {
                    // Update existing display with backlight capability
                    result->displays[j].caps |= DISPLAY_CAP_BACKLIGHT;
                    // Note: Keep existing provider (DDC) for hybrid displays
                    duplicate = true;
                    break;
                }
            }
            
            if (!duplicate)
            {
                Display* dst = &result->displays[idx];
                
                dst->id = (int)(idx + 1);
                dst->adapter_name = strdup(src->device_name); // Use device name as adapter for backlight
                dst->device_name = strdup(src->device_name);
                dst->manufacturer = NULL;
                dst->product_code = 0;
                dst->type = DISPLAY_TYPE_LAPTOP;
                dst->caps = DISPLAY_CAP_BACKLIGHT;
                dst->private_data = NULL;
                dst->provider = &backlight_provider;  // Assign backlight provider
                
                idx++;
            }
        }
    }
    
    result->count = idx;
    return 0;
}
