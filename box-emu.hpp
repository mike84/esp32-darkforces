#pragma once
#include <algorithm>
#include <string>
#include <cstdint>
#include <memory>
#include <mutex>
#include <condition_variable>
#include "gamepad_state.hpp"
struct BoxEmu {
    static BoxEmu &get(){static BoxEmu b;return b;}
    uint8_t *pool=nullptr,*video=nullptr;
    const uint16_t *colors=nullptr;
    void palette(const uint16_t *p,int n=0){colors=p;}
    void native_size(int w,int h);
    uint8_t *frame_buffer0(){return video;}
    uint8_t *frame_buffer1(){return video+64000;}
    uint8_t *romdata(){return pool;}
    void push_frame(const uint8_t *);
    GamepadState gamepad_state(bool menu);
    GamepadState touch_gamepad_state(){return {};}
    struct Pointer{int x,y,fingers;};
    Pointer touch_pointer(bool){return {};}
    std::pair<int,int> screen_to_frame(int x,int y,int,int){return {x,y};}
    void audio_sample_rate(int rate);
    void play_audio(const uint8_t *,size_t);
};
namespace fmt {
    template<class... Args> void print(const char *s,Args&&...){
        if (strstr(s,"ERROR")||strstr(s,"FAILED")) printf("%s",s);
    }
    inline std::string format(const char*,int slot){return "Cabinet "+std::to_string(slot);}
}
extern "C" void cabinet_status(int menu,int playing);
extern "C" void sound_stats(const int8_t*,const int16_t*,int,int,int);
