#include "ddc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

// DDC initialization and cleanup
int ddc_init(void) 
{
#if defined(DDCUTIL_VMAJOR) && (DDCUTIL_VMAJOR >= 2)
    return (int)ddca_init2(NULL, -1, 1, NULL);
#else
    return (int)ddca_init(NULL, -1, 1);
#endif
}

void ddc_fini(void) 
{
#ifdef ddca_fini
    ddca_fini();
#endif
}

// Utility functions
char* ddc_complain(char* str, char* fb) 
{
    str = str ? str : fb;
    size_t len = strlen(str);
    if (len > 256)
        return NULL;
    char* ret = malloc(len + 1);
    if (ret)
        memcpy(ret, str, len + 1);
    return ret;
}

// Helper function to create display handle
static int ddc_create_handle(int no, DDCA_Display_Handle* dh)
{
    DDCA_Display_Identifier did;
    int rc = (int)ddca_create_dispno_display_identifier(no, &did);
    if (rc < 0) 
        return rc;

    DDCA_Display_Ref dref;
    rc = (int)ddca_get_display_ref(did, &dref);
    if (rc < 0)
    {
        ddca_free_display_identifier(&did);
        return -1;
    }

    rc = (int)ddca_open_display2(dref, false, dh);
    ddca_free_display_identifier(&did);
    return rc;
}

// Display enumeration
int ddc_get_displays(DisplayList* _dlist)
{
    if (!_dlist)
        return -1;
    
    DDCA_Display_Info_List* dlist = NULL;
    int rc = (int)ddca_get_display_info_list2(false, &dlist);
    if (rc < 0) 
        return rc;

    if (dlist == NULL) 
        return 1;

    _dlist->displays = malloc(sizeof(Display));
    if (!_dlist->displays)
    {
        ddca_free_display_info_list(dlist);
        return -1;
    }
    
    _dlist->count = 0;
    for (int i = 0; i < dlist->ct; ++i)
    {
        const DDCA_Display_Info* info = &dlist->info[i];

        char* model = ddc_complain((char*)info->model_name, "(unknown)");
        char* mfg = ddc_complain((char*)info->mfg_id, "(unknown)");
        int prod = info->product_code;
        
        // For external displays, we'll use a generic connector name
        // In a real implementation, you'd extract this from the DDC info
        char* adapter_name = strdup("HDMI-A-1");  // Assume HDMI for now
        
        Display disp = { 
            .id = i + 1,
            .adapter_name = adapter_name,
            .device_name = model, 
            .manufacturer = mfg,
            .product_code = prod,
            .type = DISPLAY_TYPE_EXTERNAL,
            .caps = DISPLAY_CAP_DDCCI | DISPLAY_CAP_BRIGHTNESS | DISPLAY_CAP_CONTRAST | 
                    DISPLAY_CAP_GAMMA | DISPLAY_CAP_TEMPERATURE,
            .private_data = NULL,
            .provider = NULL  // Will be set by display system
        };

        if (i > 0)
        {
            Display* new_disps = realloc(_dlist->displays, (i + 1) * sizeof(Display));
            if (!new_disps)
            {
                // Cleanup on failure
                for (int j = 0; j < i; j++)
                {
                    if (_dlist->displays[j].device_name) 
                        free(_dlist->displays[j].device_name);
                    if (_dlist->displays[j].manufacturer) 
                        free(_dlist->displays[j].manufacturer);
                    if (_dlist->displays[j].adapter_name) 
                        free(_dlist->displays[j].adapter_name);
                }

                free(_dlist->displays);
                ddca_free_display_info_list(dlist);
                return -1;
            }
            _dlist->displays = new_disps;
        }
        _dlist->displays[i] = disp;
    }
    _dlist->count = dlist->ct;
    ddca_free_display_info_list(dlist);
    return 0;
}

// VCP control functions
int ddc_set_vcp(int no, uint16_t code, uint16_t val)
{
    DDCA_Display_Handle dh;
    int rc = ddc_create_handle(no, &dh);
    if (rc < 0)
        return rc;

    uint8_t hi = (uint8_t)((val >> 8) & 0xFF);
    uint8_t lo = (uint8_t)(val & 0xFF);

    rc = (int)ddca_set_non_table_vcp_value(dh, (DDCA_Vcp_Feature_Code)code, hi, lo);

    ddca_close_display(dh);
    return rc;
}

int ddc_get_vcp(int no, uint16_t code, uint16_t* cur, uint16_t* max)
{
    if (!cur || !max) 
        return -1;

    DDCA_Display_Handle dh;
    int rc = ddc_create_handle(no, &dh);
    if (rc < 0)
        return rc;

    DDCA_Any_Vcp_Value* valrec = NULL;
    rc = (int)ddca_get_any_vcp_value_using_explicit_type(dh, (DDCA_Vcp_Feature_Code)code, DDCA_NON_TABLE_VCP_VALUE, &valrec);
    if (rc >= 0 && valrec != NULL)
    {
        *cur = (uint16_t)VALREC_CUR_VAL(valrec);
        *max = (uint16_t)VALREC_MAX_VAL(valrec);
        ddca_free_any_vcp_value(valrec);
    }
    else
    {
        *cur = 0;
        *max = 0;
    }

    ddca_close_display(dh);
    return rc;
}

// Capabilities functions
char* ddc_get_capabilities_string(int no)
{
    DDCA_Display_Handle dh;
    int rc = ddc_create_handle(no, &dh);
    if (rc < 0)
        return NULL;

    char* str = NULL;
    rc = (int)ddca_get_capabilities_string(dh, &str);
    
    ddca_close_display(dh);
    
    if (rc < 0) 
        return NULL;
    
    return str;
}

DDCA_Capabilities* ddc_parse_capabilities_string(const char* str)
{
    if (!str)
        return NULL;
        
    DDCA_Capabilities* parsed_capabilities = NULL;
    DDCA_Status status = ddca_parse_capabilities_string((char*)str, &parsed_capabilities);
    
    if (status != 0)  // DDCA_STATUS_OK is 0
        return NULL;
        
    return parsed_capabilities;
}

void ddc_report_capabilities(DDCA_Capabilities* capabilities)
{
    if (!capabilities)
        return;
        
    ddca_report_parsed_capabilities(capabilities, 0);  // depth parameter
}

void ddc_free_capabilities(DDCA_Capabilities* capabilities)
{
    if (capabilities)
        ddca_free_parsed_capabilities(capabilities);
}

int ddc_get_and_report_capabilities(int no)
{
    char* str = ddc_get_capabilities_string(no);
    if (!str)
    {
        fprintf(stderr, "Failed to get capabilities string for display %d\n", no);
        return -1;
    }
    
    DDCA_Capabilities* parsed_capabilities = ddc_parse_capabilities_string(str);
    if (!parsed_capabilities)
    {
        fprintf(stderr, "Failed to parse capabilities string for display %d\n", no);
        free(str);
        return -1;
    }
    
    printf("=== Capabilities for Display %d ===\n", no);
    ddc_report_capabilities(parsed_capabilities);
    printf("\n");
    
    ddc_free_capabilities(parsed_capabilities);
    free(str);
    return 0;
}
