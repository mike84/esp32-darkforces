// The MCP23017 is wired active-low, A7 is the upper B, B0 the lower A.
static uint16_t buttons;
static volatile uint32_t useUntil,weaponUntil;
static volatile bool pausedKey;
static bool lastMenu=true;
static void pollButtons(void* unused)
{
    uint16_t last=0,raw=0;
    uint32_t held=0,start=0;
    bool combo=false;
    for(;;) {
        vTaskDelay(pdMS_TO_TICKS(8));
        uint8_t b[2];
        if(!sampleButtons(b)){pulls();continue;}
        uint16_t k=~(b[0]|b[1]<<8)&2047;
        if(k!=raw){raw=k;continue;}
        const uint32_t now=esp_timer_get_time()/1000;
        if((k&~last)&4){vol=(vol+1)%4;gain();volumeUntil=now+1200;}
        if((k&~last)&1){held=now;combo=false;}
        if(k&1){
            if(k&~1){held=now;combo=true;}
            if(now-held>=3000){esp_restart();}
        }else if((last&1)&&!combo)weaponUntil=now+155;
        if((k&~last)&64)start=now;
        if((last&64)&&!(k&64)&&!pausedKey)useUntil=now+155;
        pausedKey=(k&64) && now-start>=550;
        __atomic_store_n(&buttons,k,__ATOMIC_RELEASE);
        last=k;
    }
}
void padStart(void){
    if(xTaskCreatePinnedToCore(pollButtons,"cabpad",4096,NULL,8,NULL,0)!=pdPASS)abort();
}
uint16_t readPad(bool menu){
    uint16_t k=__atomic_load_n(&buttons,__ATOMIC_ACQUIRE);
    uint32_t now=esp_timer_get_time()/1000;
    static uint16_t suppress;
    if(menu!=lastMenu){
        suppress=k;
        weaponUntil=useUntil=0;
        lastMenu=menu;
    }
    suppress&=k;
    k&=~suppress;
    uint16_t result=0;
    if(k&8)result|=64;
    if(k&2)result|=128;
    if(k&16)result|=256;
    if(k&32)result|=512;
    if(k&1)result|=16;
    if(menu){
        if(k&256)result|=1; // A click
        if(k&128)result|=2; // B cancel
        if(k&512)result|=4; // L new agent
        if(k&1024)result|=8; // R space
        if(k&64)result|=32;
    }else{
        if(k&128)result|=1; // B shoot, Reset+B secondary
        if(k&256)result|=2; // A jump, Reset+A lamp
        if(k&512)result|=1024;
        if(k&1024)result|=2048;
        if((int32_t)(weaponUntil-now)>0)result|=8;
        if(pausedKey&&(k&64))result|=32;
        if((int32_t)(useUntil-now)>0)result|=4;
    }
    return result;
}
