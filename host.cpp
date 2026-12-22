#include "cab.h"
#include "box-emu.hpp"
#include "darkforces.hpp"
#include "arcade_hw.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "driver/i2s_std.h"
#include "driver/sdmmc_host.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
extern "C" {
#include "display_frame.h"
#include "font8x8.h"
}
static i2s_chan_handle_t dac;
static constexpr auto archive="/sdcard/roms/df/DARK.GOB";
static uint32_t millis(){return esp_timer_get_time()/1000;}
static unsigned frames,music,fx;
static bool inMenu=true;
extern "C" void cabinet_frame_done(){__atomic_add_fetch(&frames,1,__ATOMIC_RELAXED);}
extern "C" void sound_stats(const int8_t*s,const int16_t*m,int n,int effects,int midi){
#ifdef DF_PROBE
    int pm=0,ps=0;
    for(int i=0;i<n;i++){
        if(midi)pm|=m[i];
        if(effects)ps|=s[i];
    }
    if(pm)__atomic_add_fetch(&music,1,__ATOMIC_RELAXED);
    if(ps)__atomic_add_fetch(&fx,1,__ATOMIC_RELAXED);
#endif
}
void BoxEmu::audio_sample_rate(int rate){
    if(rate!=11025||dac)return;
    i2s_chan_config_t channel=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0,I2S_ROLE_MASTER);
    channel.dma_desc_num=5;channel.dma_frame_num=128;
    ESP_ERROR_CHECK(i2s_new_channel(&channel,&dac,nullptr));
    i2s_std_config_t conf={
        .clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(11025),
        .slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO),
        .gpio_cfg={.mclk=ARCADE_MCLK,.bclk=ARCADE_BCLK,.ws=ARCADE_WS,.dout=ARCADE_DOUT,.din=I2S_GPIO_UNUSED}
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(dac,&conf));
    ESP_ERROR_CHECK(i2s_channel_enable(dac));
    boardAudioCodecInit();
}
void BoxEmu::play_audio(const uint8_t *data,size_t bytes){
    const int16_t *samples=(const int16_t*)data;
    int16_t mono[512];
    assert(bytes<=sizeof mono && !(bytes%4));
    for(size_t i=0;i<bytes/2;i+=2)mono[i+1]=mono[i]=(samples[i]+samples[i+1])/2;
    size_t done=0;
    arcadeScale(mono,bytes);    ESP_ERROR_CHECK(i2s_channel_write(dac,mono,bytes,&done,portMAX_DELAY));
}
void BoxEmu::native_size(int w,int h){
    if(w!=320||h!=200){printf("Unexpected video size %dx%d\n",w,h);abort();}
}
#ifdef DF_PROBE
static int mode=-1;
static uint32_t changed;
static void snapshot(const uint8_t*ptr,const uint16_t*palette){
    static int last=-1;
    if(mode==last || mode<1 || (mode==4 && inMenu) || millis()-changed < (mode==2?21000:mode==4?1800:1300))return;
    if(mode==4 && !(palette[1]|palette[16]|palette[128]|palette[255]))return;
    last=mode;
    const char hex[]="0123456789abcdef";
    auto dump=[&](const uint8_t*src,int n,int step){
        char line[1025];
        for(int i=0;i<n;i++){uint8_t p=src[i*step];line[i*2]=hex[p>>4];line[i*2+1]=hex[p&15];}
        line[n*2]=0;printf("!%s\n",line);
    };
    printf("@SNAP %d\n",mode);
    dump((const uint8_t*)palette,512,1);
    for(int y=0;y<200;y+=2)dump(ptr+y*320,160,2);
    printf("@CAPEND\n");
}
#endif
void BoxEmu::push_frame(const uint8_t *ptr){
    if(!ptr||!colors)return;
#ifdef DF_PROBE
    snapshot(ptr,colors);
#endif
    auto f=displayAcquireFrame();
    f->rows=200;
    memcpy(f->pixels,ptr,64000);
    for(int i=0;i<256;i++)f->palette[i]=__builtin_bswap16(colors[i]);
    displaySubmitFrame(f);
}
static void screen(const char *message){
    auto f=displayAcquireFrame();
    f->rows=200;
    memset(f->pixels,0,64000);
    f->palette[0]=0x0000;
    f->palette[1]=0xffff;
    f->palette[2]=__builtin_bswap16(0xfee0);
    auto text=[&](int row,const char *s,int c){
        for(int i=0;s[i]&&i<40;i++)for(int y=0;y<8;y++)for(int x=0;x<8;x++)
            if(font8x8_basic[(int)s[i]][y]&(1<<x))f->pixels[(row+y)*320+160-4*strlen(s)+8*i+x]=c;
    };
    text(15,"STAR WARS   /   DARK FORCES",2);
    text(38,"L  New agent      Start  Confirm",1);
    text(53,"Reset + stick  Type name",1);
    text(82,"A  Jump      B  Fire      L/R  Strafe",1);
    text(97,"Start  Use      Hold Start  Menu",1);
    text(112,"Reset  Weapon     Hold Reset  Restart",1);
    text(143,"Reset + B  Alt fire     + A  Lamp",1);
    text(158,"Reset + Up  Map     + Down  Crouch",1);
    text(183,message,2);
    displaySubmitFrame(f);
}
extern "C" void cabinet_status(int menu,int playing){inMenu=menu;}
#ifdef DF_PROBE
extern "C" void probe_mode(int m){
    if(m!=mode){
        mode=m;changed=millis();
        printf("@MODE %d at %u\n",m,(unsigned)changed);
    }
}
static uint16_t testPad(){
    unsigned t=millis()-changed;
    auto pulse=[&](unsigned n){return t>=n&&t<n+148;};
    if(mode==2 && t>32000 && t%1300<155)return 2;
    if(mode==1){
        if(pulse(700))return 4;
        if(pulse(1400)||pulse(1900))return 16|512;
        if(t>=2500 && (t-2500)%1200<175)return 32;
    }
    if(mode==3 && t>2000 && t%1500<170)return 32;
    if(mode==4){
        static uint32_t entered=0;
        if(!entered && !inMenu){entered=millis(); printf("@READY %u\n",t);}
        if(!entered)return 0;
        t=millis()-entered;
        if(t<3500)return 0;
        if(t<5000)return 64;
        if(t<7200)return 1|1024;
        if(t<8600)return 2048|2;
        if(t<10000)return 256;
        if(t<12500)return 64|1;
        if(t>17000){printf("@DF DONE\n");fflush(stdout);esp_restart();}
    }
    return 0;
}
#endif
GamepadState BoxEmu::gamepad_state(bool menu){
    GamepadState g{};
#ifdef DF_PROBE
    g.buttons=testPad();
#else
    g.buttons=readPad(menu);
#endif
    return g;
}
static bool mountCard(){
    sdmmc_host_t host=SDMMC_HOST_DEFAULT();
    host.flags=SDMMC_HOST_FLAG_1BIT;
    host.max_freq_khz=SDMMC_FREQ_DEFAULT;
    sdmmc_slot_config_t slot=SDMMC_SLOT_CONFIG_DEFAULT();
    slot.width=1;slot.clk=ARCADE_CLK;slot.cmd=ARCADE_CMD;slot.d0=ARCADE_D0;
    slot.flags|=SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
    esp_vfs_fat_sdmmc_mount_config_t cfg={};
    cfg.max_files=26;
    sdmmc_card_t *card=nullptr;
    return esp_vfs_fat_sdmmc_mount("/sdcard",&host,&slot,&cfg,&card)==ESP_OK;
}
static void run(void*){
    boardInit();displayInit();padStart();
    screen("Loading from microSD");
    if(!mountCard()){screen("Cannot mount microSD");vTaskDelay(4000);esp_restart();}
    auto &box=BoxEmu::get();
    box.pool=(uint8_t*)heap_caps_malloc(4<<20,MALLOC_CAP_SPIRAM);
    box.video=(uint8_t*)heap_caps_calloc(2,64000,MALLOC_CAP_SPIRAM);
    if(!box.pool||!box.video)abort();
    init_darkforces(archive,box.pool,4<<20);
    while(!darkforces_quit_requested()){
        run_darkforces_rom();
#ifdef DF_PROBE
        static unsigned last,fc;
        unsigned now=millis();
        if(now-last>=1000){
            unsigned n=__atomic_load_n(&frames,__ATOMIC_RELAXED);
            printf("@DF mode=%d menu=%d dt=%u frames=%u music=%u sfx=%u int=%u ext=%u stack=%u\n",
              mode,inMenu,now-last,n-fc,__atomic_load_n(&music,__ATOMIC_RELAXED),__atomic_load_n(&fx,__ATOMIC_RELAXED),
              (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),(unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
              (unsigned)uxTaskGetStackHighWaterMark(nullptr));
            last=now;fc=n;
        }
#endif
    }
    esp_restart();
}
extern "C" void app_main(){
    if(xTaskCreatePinnedToCore(run,"df",48*1024,nullptr,5,nullptr,1)!=pdPASS)abort();
}
