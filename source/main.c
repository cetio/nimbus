#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <ctype.h>
#include "display.h"
#include "ddc.h"

static int disp_id = -1;
static char* disp_name = NULL;

typedef enum
{
    CMD_TYPE_VCP,
    CMD_TYPE_LIGHT,
    CMD_TYPE_BRIGHTNESS,
    CMD_TYPE_BACKLIGHT,
    CMD_TYPE_CONTRAST,
    CMD_TYPE_GAMMA,
    CMD_TYPE_TEMPERATURE,
    CMD_TYPE_RESET
} CommandType;

typedef struct
{
    CommandType type;
    uint16_t vcp_code;
    uint16_t val;
    bool is_pct;
    unsigned int min : 1;
    unsigned int max : 1;
    unsigned int block : 1;
    unsigned int per : 1;
    char* orig;
} Command;

typedef struct 
{
    const char* name;
    CommandType type;
} CommandEntry;

static const CommandEntry cmd_table[] = {
    {"light", CMD_TYPE_LIGHT}, {"brightness", CMD_TYPE_LIGHT},
    {"backlight", CMD_TYPE_BACKLIGHT}, {"contrast", CMD_TYPE_CONTRAST},
    {"gamma", CMD_TYPE_GAMMA}, {"temperature", CMD_TYPE_TEMPERATURE}
};

Display* find_disp(DisplayList* dlist);
int parse_disp_opt(int argc, char** argv, int* arg_idx);
int parse_cmd(const char* input, Command* cmd);
void free_cmd(Command* cmd);
int exec_set_cmd(Display* disp, const Command* cmd);
int exec_get_cmd(Display* disp, const Command* cmd);
bool display_supports_command(const Display* disp, CommandType type);

bool display_supports_command(const Display* disp, CommandType type)
{
    if (!disp)
        return false;
    
    switch (type)
    {
        case CMD_TYPE_LIGHT:
        case CMD_TYPE_BRIGHTNESS:
            return display_has_backlight(disp) || display_has_brightness(disp);
        case CMD_TYPE_BACKLIGHT:
            return display_has_backlight(disp);
        case CMD_TYPE_CONTRAST:
            return display_has_contrast(disp);
        case CMD_TYPE_GAMMA:
            return display_has_gamma(disp);
        case CMD_TYPE_TEMPERATURE:
            return display_has_temperature(disp);
        case CMD_TYPE_VCP:
            return display_has_ddcci(disp);
        default:
            return false;
    }
}

void cmd_help()
{
    printf("Usage: nimbus <command>\n");
    printf("Options:\n");
    printf("  -d {index}                     | Select display by index (0-based)\n");
    printf("  --display {name|adapter}       | Select display by name or adapter\n");
    printf("\nCommands:\n");
    printf("  help                           | Show this help message\n");
    printf("  list                           | List all available displays\n");
    printf("  set {vcp}={value}              | Set VCP code to value (hexadecimal)\n");
    printf("  set {label}={value}[%%]        | Set label to value (percentage supported)\n");
    printf("  get {vcp}[%%]...               | Get VCP code values\n");
    printf("  get [min/]{label}[%%][/max]... | Get label values (supports min/max ranges)\n");
    printf("\nDisplay Selection:\n");
    printf("  If no display is specified, commands will use the first available display\n");
    printf("  that supports the requested feature. Use 'nimbus list' to see available\n");
    printf("  displays and their capabilities.\n");
    printf("\nSupported Labels:\n");
    printf("  light/brightness               | Backlight or brightness (prefers backlight)\n");
    printf("  backlight                      | Backlight control only\n");
    printf("  contrast                       | Display contrast\n");
    printf("  gamma                          | Gamma correction\n");
    printf("  temperature                    | Color temperature\n");
    printf("\nExamples:\n");
    printf("  nimbus list                                    # List all displays\n");
    printf("  nimbus -d 1 set light=50%%                     # Set brightness on display 1\n");
    printf("  nimbus --display HDMI-A-1 get contrast         # Get contrast from HDMI display\n");
    printf("  nimbus set 10=80                               # Set VCP code 10 to 80\n");
    printf("  nimbus set gamma=75                            # Set gamma to 75\n");
    printf("  nimbus set temperature=6500                    # Set color temperature to 6500K\n");
}

void cmd_list()
{
    if (display_init() < 0)
    {
        fprintf(stderr, "Failed to initialize display system\n");
        return;
    }
    
    DisplayList dlist = {0};
    if (display_get_all(&dlist) < 0)
    {
        fprintf(stderr, "Failed to get display list\n");
        display_cleanup();
        return;
    }
    
    printf("Found %zu display(s):\n", dlist.count);
    for (size_t i = 0; i < dlist.count; i++)
        display_print_info(&dlist.displays[i]);
    
    display_free_list(&dlist);
    display_cleanup();
}

int parse_vcp_val(const char* str, uint16_t* val)
{
    if (!str || !val)
        return -1;
    
    size_t len = strlen(str);
    if (len > 8)
        return -1;
    
    char* endptr;
    unsigned long parsed = strtoul(str, &endptr, 16);
    
    if (*endptr != '\0' || parsed > 0xFFFF)
        return -1;
    
    *val = (uint16_t)parsed;
    return 0;
}

int parse_label_val(const char* str, uint16_t* val, bool* is_pct)
{
    if (!str || !val || !is_pct)
        return -1;
    
    size_t len = strlen(str);
    if (len > 32)
        return -1;
    
    *is_pct = false;
    if (len > 0 && str[len - 1] == '%')
    {
        *is_pct = true;
        // Use stack allocation instead of malloc
        // TODO: Sanitize length or fallback to malloc for safety
        char* pct_str = alloca(len);
        memcpy(pct_str, str, len - 1);
        pct_str[len - 1] = '\0';
        
        char* endptr;
        double pct = strtod(pct_str, &endptr);
        
        if (*endptr != '\0' || pct < 0.0 || pct > 100.0)
            return -1;
        
        *val = (uint16_t)pct;
        return 0;
    }
    
    // Parse as a regular number
    char* endptr;
    unsigned long parsed = strtoul(str, &endptr, 10);
    
    if (*endptr != '\0' || parsed > 0xFFFF)
        return -1;
    
    *val = (uint16_t)parsed;
    return 0;
}


static char* trim_spaces(char* s)
{
    if (!s) 
        return s;

    while (*s && isspace((unsigned char)*s)) 
        s++;
    char* end = s + strlen(s);

    while (end > s && isspace((unsigned char)end[-1])) 
        end--;
    *end = '\0';
    return s;
}

// TODO: This is horribly ugly.
static void split_commalist(char* arg, char** items, size_t* cnt, size_t max_items)
{
    *cnt = 0;
    if (!arg || !items || !cnt) 
        return;

    char* p = arg;
    while (p && *p && *cnt < max_items)
    {
        char* comma = strchr(p, ',');
        if (comma) 
            *comma = '\0';

        items[*cnt] = trim_spaces(p);
        (*cnt)++;
        if (!comma) 
            break;
        p = comma + 1;
    }
}

// TODO: This is also horribly ugly.
void cmd_set(int argc, char** argv)
{
    if (argc < 3)
    {
        fprintf(stderr, "Usage: nimbus set {vcp}={value} or {label}={value}[%%]\n");
        return;
    }
    
    if (display_init() < 0)
    {
        fprintf(stderr, "Failed to initialize display system\n");
        return;
    }
    
    DisplayList dlist = {0};
    
    if (display_get_all(&dlist) < 0)
    {
        fprintf(stderr, "Failed to get display list\n");
        display_cleanup();
        return;
    }
    
    for (int i = 2; i < argc; i++)
    {
        char* arg = argv[i];
        char* items[32];
        size_t len = 0;
        split_commalist(arg, items, &len, 32);
        for (size_t it = 0; it < len; it++)
        {
            char* pair = items[it];
            char* equals = strchr(pair, '=');
            if (!equals)
            {
                fprintf(stderr, "Invalid format: %s (expected key=value)\n", pair);
                continue;
            }

            *equals = '\0';
            char* key = pair;
            char* val_str = equals + 1;

            // Parse the command.
            Command cmd = {0};
            if (parse_cmd(key, &cmd) < 0)
            {
                fprintf(stderr, "Invalid command: %s\n", key);
                continue;
            }

            // Parse the value.
            if (cmd.type == CMD_TYPE_VCP)
            {
                if (parse_vcp_val(val_str, &cmd.val) < 0)
                {
                    fprintf(stderr, "Invalid VCP value format: %s\n", val_str);
                    free_cmd(&cmd);
                    continue;
                }
            }
            else
            {
                if (parse_label_val(val_str, &cmd.val, &cmd.is_pct) < 0)
                {
                    fprintf(stderr, "Invalid value format: %s\n", val_str);
                    free_cmd(&cmd);
                    continue;
                }
            }

            Display* disp = find_disp(&dlist);
            // If no specific display selected, find one that supports the command.
            if (!disp && disp_id == -1 && !disp_name)
            {
                for (size_t j = 0; j < dlist.count; j++)
                {
                    if (display_supports_command(&dlist.displays[j], cmd.type))
                    {
                        disp = &dlist.displays[j];
                        break;
                    }
                }
            }

            if (!disp)
            {
                fprintf(stderr, "No display found that supports '%s'\n", key);
                free_cmd(&cmd);
                continue;
            }

            // Execute the command.
            if (exec_set_cmd(disp, &cmd) < 0)
                fprintf(stderr, "Failed to set %s to %s\n", key, val_str);

            free_cmd(&cmd);
        }
    }
    
    display_free_list(&dlist);
    display_cleanup();
}

void cmd_get(int argc, char** argv)
{
    if (argc < 3)
    {
        fprintf(stderr, "Usage: nimbus get {vcp}... or [min/]{label}[/max]...\n");
        return;
    }
    
    if (display_init() < 0)
    {
        fprintf(stderr, "Failed to initialize display system\n");
        return;
    }
    
    DisplayList dlist = {0};
    if (display_get_all(&dlist) < 0)
    {
        fprintf(stderr, "Failed to get display list\n");
        display_cleanup();
        return;
    }
    
    for (int i = 2; i < argc; i++)
    {
        char* arg = argv[i];

        char* items[64];
        size_t len = 0;
        split_commalist(arg, items, &len, 64);
        for (size_t it = 0; it < len; it++)
        {
            char* token = items[it];

            // Parse the command
            Command cmd = {0};
            if (parse_cmd(token, &cmd) < 0)
            {
                fprintf(stderr, "Invalid command: %s\n", token);
                continue;
            }

            Display* disp = find_disp(&dlist);
            // If no specific display selected, find one that supports the command.
            // TODO: Redundant?
            if (!disp && disp_id == -1 && !disp_name)
            {
                for (size_t j = 0; j < dlist.count; j++)
                {
                    if (display_supports_command(&dlist.displays[j], cmd.type))
                    {
                        disp = &dlist.displays[j];
                        break;
                    }
                }
            }

            if (!disp)
            {
                fprintf(stderr, "No display found that supports '%s'\n", token);
                free_cmd(&cmd);
                continue;
            }

            // Execute the command.
            if (exec_get_cmd(disp, &cmd) < 0)
            {
                fprintf(stderr, "Failed to get %s\n", token);
            }

            free_cmd(&cmd);
        }
    }
    
    display_free_list(&dlist);
    display_cleanup();
}

int parse_disp_opt(int argc, char** argv, int* arg_idx)
{
    if (*arg_idx >= argc - 1)
        return -1;
    
    char* opt = argv[*arg_idx];
    char* val = argv[*arg_idx + 1];
    
    if (strcmp(opt, "-d") == 0 || strcmp(opt, "--display") == 0)
    {
        if (!val || val[0] == '-' || strlen(val) == 0 || strlen(val) > 256)
            return -1;
        
        // Check if it's a numeric index.
        char* endptr;
        long idx = strtol(val, &endptr, 10);
        
        if (*endptr == '\0' && idx >= 0 && idx <= 999)
        {
            disp_id = (int)idx;
        }
        else
        {
            // Display name or adapter.
            disp_name = strdup(val);
            if (!disp_name)
                return -1;
        }
        *arg_idx += 2;
        return 0;
    }
    
    return -1;
}

Display* find_disp(DisplayList* dlist)
{
    if (!dlist || dlist->count == 0)
        return NULL;
    
    // If no selection made, return first display.
    if (disp_id == -1 && !disp_name)
        return &dlist->displays[0];
    
    if (disp_id >= 0)
    {
        for (size_t i = 0; i < dlist->count; i++)
        {
            if (dlist->displays[i].id == disp_id)
                return &dlist->displays[i];
        }
        fprintf(stderr, "Display with ID %d not found\n", disp_id);
        return NULL;
    }
    
    // Search by name/adapter.
    if (disp_name)
    {
        for (size_t i = 0; i < dlist->count; i++)
        {
            const char* adapter = display_get_adapter_name(&dlist->displays[i]);
            const char* device = display_get_device_name(&dlist->displays[i]);
            
            if ((adapter && strcmp(adapter, disp_name) == 0) ||
                (device && strcmp(device, disp_name) == 0))
                return &dlist->displays[i];
        }
        fprintf(stderr, "Display with name '%s' not found\n", disp_name);
        return NULL;
    }
    
    return NULL;
}

int parse_cmd(const char* input, Command* cmd)
{
    if (!input || !cmd)
        return -1;
    
    size_t ilen = strlen(input);
    if (ilen > 256)
        return -1;
    
    memset(cmd, 0, sizeof(Command));
    cmd->orig = strdup(input);
    if (!cmd->orig)
        return -1;
    
    // Check if it's a VCP command (hexadecimal).
    if (ilen <= 4 && strspn(input, "0123456789ABCDEFabcdef") == ilen)
    {
        cmd->type = CMD_TYPE_VCP;
        if (parse_vcp_val(input, &cmd->vcp_code) < 0)
        {
            free(cmd->orig);
            return -1;
        }
        return 0;
    }
    
    // Check for VCP command with percentage suffix.
    if (ilen > 1 && input[ilen - 1] == '%')
    {
        char* vcp_str = alloca(ilen);
        memcpy(vcp_str, input, ilen - 1);
        vcp_str[ilen - 1] = '\0';
        
        if (strlen(vcp_str) <= 4 && strspn(vcp_str, "0123456789ABCDEFabcdef") == strlen(vcp_str))
        {
            cmd->type = CMD_TYPE_VCP;
            cmd->per = 1;
            if (parse_vcp_val(vcp_str, &cmd->vcp_code) < 0)
            {
                free(cmd->orig);
                return -1;
            }
            return 0;
        }
    }
    
    char* label = alloca(ilen + 1);
    if (!label)
    {
        free(cmd->orig);
        return -1;
    }
    memcpy(label, input, ilen + 1);
    
    // Handle range specifications (min/label/max, label/max, etc.).
    bool want_min = false;
    bool want_max = false;
    bool block_format = false;
    
    // Check for min_/max_ prefixes
    size_t len = strlen(label);
    if (len > 4 && strncmp(label, "min_", 4) == 0)
    {
        want_min = true;
        memmove(label, label + 4, len - 4);
        label[len - 4] = '\0';
    }
    else if (len > 4 && strncmp(label, "max_", 4) == 0)
    {
        want_max = true;
        memmove(label, label + 4, len - 4);
        label[len - 4] = '\0';
    }
    
    // Parse min/label/max format
    if (strncmp(label, "min/", 4) == 0)
    {
        want_min = true;
        block_format = true;
        label += 4;
    }
    char* slash_max = strstr(label, "/max");
    if (slash_max)
    {
        want_max = true;
        block_format = true;
        *slash_max = '\0';
    }
    
    size_t label_len = strlen(label);
    if (label_len > 0 && label[label_len - 1] == '%')
    {
        cmd->per = 1;
        label[label_len - 1] = '\0';
    }
    
    cmd->min = want_min ? 1 : 0;
    cmd->max = want_max ? 1 : 0;
    cmd->block = block_format ? 1 : 0;
    
    cmd->type = CMD_TYPE_VCP; // default
    for (size_t i = 0; i < sizeof(cmd_table) / sizeof(cmd_table[0]); i++)
    {
        if (strcmp(label, cmd_table[i].name) == 0)
        {
            cmd->type = cmd_table[i].type;
            break;
        }
    }
    
    if (cmd->type == CMD_TYPE_VCP)
    {
        free(cmd->orig);
        return -1;
    }
    return 0;
}

void free_cmd(Command* cmd)
{
    if (cmd)
    {
        if (cmd->orig)
        {
            free(cmd->orig);
            cmd->orig = NULL;
        }
    }
}

// TODO: Really bad.
typedef struct 
{
    CommandType type;
    bool (*check_func)(const Display*);
    int (*set_func)(const Display*, uint16_t);
    int (*set_percent_func)(const Display*, float);
    const char* name;
} SetCommandEntry;

static int generic_set_vcp(const Display* disp, uint16_t value)
{ 
    return ddc_set_vcp(disp->id, 0, value); 
}

static const SetCommandEntry set_commands[] = {
    {CMD_TYPE_VCP, NULL, generic_set_vcp, NULL, "VCP"},
    {CMD_TYPE_LIGHT, display_has_brightness, display_set_brightness, display_set_brightness_percent, "brightness"},
    {CMD_TYPE_BACKLIGHT, display_has_backlight, display_set_brightness, display_set_brightness_percent, "backlight"},
    {CMD_TYPE_CONTRAST, display_has_contrast, display_set_contrast, NULL, "contrast"},
    {CMD_TYPE_GAMMA, display_has_gamma, display_set_gamma, NULL, "gamma"},
    {CMD_TYPE_TEMPERATURE, display_has_temperature, display_set_temperature, NULL, "temperature"}
};

int exec_set_cmd(Display* disp, const Command* cmd)
{
    if (!disp || !cmd)
        return -1;
    
    if (cmd->type == CMD_TYPE_VCP)
    {
        if (ddc_set_vcp(disp->id, cmd->vcp_code, cmd->val) < 0)
        {
            fprintf(stderr, "Failed to set VCP %04X to %04X on display %d\n", 
                    cmd->vcp_code, cmd->val, disp->id);
            return -1;
        }
        printf("Set VCP %04X to %04X on display %d\n", 
               cmd->vcp_code, cmd->val, disp->id);
        return 0;
    }
    
    for (size_t i = 0; i < sizeof(set_commands) / sizeof(set_commands[0]); i++)
    {
        if (set_commands[i].type == cmd->type)
        {
            if (set_commands[i].check_func && !set_commands[i].check_func(disp))
            {
                fprintf(stderr, "Display %d does not support %s\n", disp->id, set_commands[i].name);
                return -1;
            }
            
            if (cmd->is_pct && set_commands[i].set_percent_func)
            {
                if (set_commands[i].set_percent_func(disp, (float)cmd->val) < 0)
                    return -1;
            }
            else
            {
                if (cmd->is_pct)
                {
                    // Convert percentage to absolute value
                    uint16_t cur = 0, max = 0;
                    if (display_get_brightness(disp, &cur, &max) < 0)
                        return -1;
                    uint16_t new_val = (uint16_t)((float)max * ((float)cmd->val / 100.0f));
                    if (set_commands[i].set_func(disp, new_val) < 0)
                        return -1;
                }
                else
                {
                    if (set_commands[i].set_func(disp, cmd->val) < 0)
                        return -1;
                }
            }
            
            printf("Set %s to %s on display %d\n", 
                   set_commands[i].name, cmd->is_pct ? "percentage" : "value", disp->id);
            return 0;
        }
    }
    
    fprintf(stderr, "Unsupported command type for set operation\n");
    return -1;
}

typedef struct 
{
    CommandType type;
    bool (*check_func)(const Display*);
    int (*get_func)(const Display*, uint16_t*, uint16_t*);
    const char* name;
} GetCommandEntry;

static const GetCommandEntry get_commands[] = {
    {CMD_TYPE_LIGHT, display_has_brightness, display_get_brightness, "brightness"},
    {CMD_TYPE_BACKLIGHT, display_has_backlight, display_get_brightness, "backlight"},
    {CMD_TYPE_CONTRAST, display_has_contrast, display_get_contrast, "contrast"},
    {CMD_TYPE_GAMMA, display_has_gamma, display_get_gamma, "gamma"},
    {CMD_TYPE_TEMPERATURE, display_has_temperature, display_get_temperature, "temperature"}
};

static void print_value(uint16_t cur, uint16_t max, uint16_t minv, const Command* cmd)
{
    if (cmd->per && max > 0)
    {
        float pct = (float)cur * 100.0f / (float)max;
        printf("%.1f%%\n", pct);
    }
    else if (cmd->block)
    {
        if (cmd->min && cmd->max)
            printf("%u/%u/%u\n", minv, cur, max);
        else if (cmd->min)
            printf("%u/%u\n", minv, cur);
        else if (cmd->max)
            printf("%u/%u\n", cur, max);
        else
            printf("%u\n", cur);
    }
    else
    {
        if (cmd->min && !cmd->max)
            printf("%u\n", minv);
        else if (!cmd->min && cmd->max)
            printf("%u\n", max);
        else
            printf("%u\n", cur);
    }
}

int exec_get_cmd(Display* disp, const Command* cmd)
{
    if (!disp || !cmd)
        return -1;
    
    // Handle VCP commands
    if (cmd->type == CMD_TYPE_VCP)
    {
        uint16_t cur, max;
        if (ddc_get_vcp(disp->id, cmd->vcp_code, &cur, &max) < 0)
        {
            fprintf(stderr, "Failed to get VCP %04X from display %d\n", 
                    cmd->vcp_code, disp->id);
            return -1;
        }
        if (cmd->per && max > 0)
        {
            float pct = (float)cur * 100.0f / (float)max;
            printf("%.1f%%\n", pct);
        }
        else
        {
            printf("VCP %04X: %d/%d (display %d)\n", 
                   cmd->vcp_code, cur, max, disp->id);
        }
        return 0;
    }
    
    
    // Handle generic commands using lookup table
    for (size_t i = 0; i < sizeof(get_commands) / sizeof(get_commands[0]); i++)
    {
        if (get_commands[i].type == cmd->type)
        {
            if (get_commands[i].check_func && !get_commands[i].check_func(disp))
            {
                fprintf(stderr, "Display %d does not support %s\n", disp->id, get_commands[i].name);
                return -1;
            }
            
            uint16_t cur = 0, max = 0;
            if (get_commands[i].get_func(disp, &cur, &max) < 0)
                return -1;
            
            // For temperature, calculate actual min value (3000K base)
        uint16_t minv = (cmd->type == CMD_TYPE_TEMPERATURE) ? 0 : 0;
        print_value(cur, max, minv, cmd);
            return 0;
        }
    }
    
    fprintf(stderr, "Unsupported command type for get operation\n");
    return -1;
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        cmd_help();
        return 1;
    }
    
    // Parse display selection options
    int arg_idx = 1;
    while (arg_idx < argc - 1)
    {
        if (parse_disp_opt(argc, argv, &arg_idx) < 0)
            break;
    }
    
    // Get the command (skip display options)
    char* cmd = argv[arg_idx];
    
    if (strcmp(cmd, "help") == 0)
        cmd_help();
    else if (strcmp(cmd, "list") == 0)
        cmd_list();
    else if (strcmp(cmd, "set") == 0)
    {
        // Adjust argc and argv to skip display options
        int new_argc = argc - (arg_idx - 1);
        char** new_argv = &argv[arg_idx - 1];
        new_argv[0] = argv[0]; // Keep program name
        cmd_set(new_argc, new_argv);
    }
    else if (strcmp(cmd, "get") == 0)
    {
        // Adjust argc and argv to skip display options
        int new_argc = argc - (arg_idx - 1);
        char** new_argv = &argv[arg_idx - 1];
        new_argv[0] = argv[0]; // Keep program name
        cmd_get(new_argc, new_argv);
    }
    else
    {
        fprintf(stderr, "Unknown command: %s\n", cmd);
        cmd_help();
        return 1;
    }
    
    // Cleanup
    if (disp_name)
    {
        free(disp_name);
        disp_name = NULL;
    }
    
    return 0;
}