#include "backlight.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

// Utility functions
size_t backlight_get_specifier(const char* dev, const char* subset, char** path) 
{
    if (!dev || !subset)
        return 0;
    
    // Validate device name (no path traversal)
    for (const char* p = dev; *p; p++) 
    {
        if (*p == '/' || *p == '\\' || *p == '.' || *p == '\0')
            return 0;
    }
    
    size_t dev_len = strlen(dev);
    size_t subset_len = strlen(subset);
    
    // Check for overflow
    if (dev_len > 64 || subset_len > 32)
        return 0;
    
    size_t len = sizeof("/sys/class/backlight/") + dev_len + subset_len;
    if (path == NULL)
        return len;
    
    if (*path == NULL)
    {
        if (len < PATH_MAX)
            *path = malloc(len + 1);
        else
            return 0;

        if (!*path)
            return 0;
    }
    
    // Safe string construction
    char* p = *path;
    p = stpcpy(p, "/sys/class/backlight/");
    p = stpcpy(p, dev);
    p = stpcpy(p, subset);
    *p = '\0';
    return len;
}

// Helper functions to reduce code duplication
static int backlight_read(const char* dev, const char* subset)
{
    if (!dev)
        return -1;
    
    char* path = NULL;
    size_t len = backlight_get_specifier(dev, subset, &path);
    if (len == 0 || !path)
        return -1;

    FILE* file = fopen(path, "r");
    int cur = -1;
    if (file != NULL)
    {
        int ret = fscanf(file, "%d", &cur);
        fclose(file);
        if (ret != 1)
            cur = -1;
    }
    
    free(path);
    return cur;
}

static int backlight_write(const char* dev, const char* subset, int value)
{
    if (!dev || value < 0)
        return -1;
    
    char* path = NULL;
    size_t len = backlight_get_specifier(dev, subset, &path);
    if (len == 0 || !path)
        return -1;

    FILE* file = fopen(path, "w");
    int ret = -1;
    if (file != NULL)
    {
        ret = fprintf(file, "%d", value);
        fclose(file);
        ret = ret > 0 ? 0 : -1;
    }
    
    free(path);
    return ret;
}

// Backlight display enumeration
int backlight_get_displays(DisplayList* dlist)
{
    if (!dlist)
        return -1;
    
    DIR* dir = opendir("/sys/class/backlight/");
    if (dir == NULL)
        return 1;

    dlist->displays = malloc(sizeof(Display));
    if (!dlist->displays)
    {
        closedir(dir);
        return -1;
    }
    
    dlist->count = 0;
    struct dirent* ent;
    size_t i = 0;
    
    while ((ent = readdir(dir)) != NULL)
    {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0)
            continue;
        
        // Validate device name length
        size_t name_len = strlen(ent->d_name);
        if (name_len == 0 || name_len > 64)
            continue;
        
        char* dev = malloc(name_len + 1);
        if (!dev)
        {
            // Cleanup on failure
            for (size_t j = 0; j < i; j++)
                if (dlist->displays[j].device_name) 
                    free(dlist->displays[j].device_name);

            free(dlist->displays);
            closedir(dir);
            return -1;
        }
        memcpy(dev, ent->d_name, name_len + 1);
        
        Display disp = { 
            .id = (int)(i + 1),
            .adapter_name = NULL,  // Will be set by display system
            .device_name = dev,
            .manufacturer = NULL,
            .product_code = 0,
            .type = DISPLAY_TYPE_LAPTOP,
            .caps = DISPLAY_CAP_BACKLIGHT,
            .private_data = NULL
        };

        if (i > 0)
        {
            Display* new_disps = realloc(dlist->displays, (i + 1) * sizeof(Display));
            if (!new_disps)
            {
                // Cleanup on failure
                for (size_t j = 0; j < i; j++)
                    if (dlist->displays[j].device_name) 
                        free(dlist->displays[j].device_name);
                    
                free(dlist->displays);
                free(dev);
                closedir(dir);
                return -1;
            }
            dlist->displays = new_disps;
        }
        dlist->displays[i++] = disp;
    }
    
    dlist->count = i;
    closedir(dir);
    return 0;
}

// Backlight control functions
int backlight_get_brightness(const char* dev)
{
    return backlight_read(dev, "/brightness");
}

int backlight_set_brightness(const char* dev, int val)
{
    return backlight_write(dev, "/brightness", val);
}

int backlight_get_max_brightness(const char* dev)
{
    return backlight_read(dev, "/max_brightness");
}

int backlight_set_brightness_percent(const char* dev, float per)
{
    if (!dev || per < 0.0f || per > 100.0f)
        return -1;
    
    int max = backlight_get_max_brightness(dev);
    if (max < 0)
        return -1;
    
    int val = (int)(max * (per / 100.0f));
    return backlight_set_brightness(dev, val);
}
