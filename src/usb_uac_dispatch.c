#include "usb_uac_dispatch.h"
#define BACKEND_COUNT 4
static usb_uac_backend_ops_t backends[BACKEND_COUNT];
static bool registered[BACKEND_COUNT];
static usb_uac_persona_t active=USB_UAC_PERSONA_NONE;
static bool valid(usb_uac_persona_t p){return p>USB_UAC_PERSONA_NONE && p<BACKEND_COUNT;}
bool usb_uac_register_backend(usb_uac_persona_t p,const usb_uac_backend_ops_t *ops){
 if(!valid(p)||!ops)return false; backends[p]=*ops; registered[p]=true; return true;
}
bool usb_uac_select_backend(usb_uac_persona_t p){
 if(p==USB_UAC_PERSONA_NONE){active=p;return true;}
 if(!valid(p)||!registered[p])return false; active=p;return true;
}
usb_uac_persona_t usb_uac_active_backend(void){return active;}
void usb_uac_dispatch_open(uint8_t b,uint8_t i){if(active&&backends[active].open)backends[active].open(b,i);}
void usb_uac_dispatch_close(uint8_t b,uint8_t i){if(active&&backends[active].close)backends[active].close(b,i);}
void usb_uac_dispatch_set_volume(uint8_t b,uint8_t e,uint8_t c,int v){if(active&&backends[active].set_volume)backends[active].set_volume(b,e,c,v);}
void usb_uac_dispatch_set_mute(uint8_t b,uint8_t e,uint8_t c,bool m){if(active&&backends[active].set_mute)backends[active].set_mute(b,e,c,m);}
uint32_t usb_uac_dispatch_get_sampling_freq(uint8_t b,uint8_t e){return active&&backends[active].get_sampling_freq?backends[active].get_sampling_freq(b,e):0;}
