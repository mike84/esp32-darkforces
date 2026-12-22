"""Build the native DOS-data Force Engine port for the Freenove, from clean checkouts."""
from pathlib import Path
import re,sys,shutil,subprocess
src=sources['df-src']
box=sources['df-box']
here=Path(__file__).resolve().parent
probe='--probe' in sys.argv
for p,rev in [(src,'6e9a038fd75bf57db43af6df28632a663d39f031'),(box,'7353f2dff9416347e4fc022ad5b7f4bbc71bd66d')]:
    assert subprocess.check_output(['git','-C',str(p),'rev-parse','HEAD']).decode().strip()==rev

def put(name,data):
    p=app/name
    p.parent.mkdir(exist_ok=True,parents=True)
    if isinstance(data,str):data=data.encode()
    if not p.exists() or p.read_bytes()!=data:p.write_bytes(data)
def splice(s,start,end,text):
    a=s.index(start)
    return s[:a]+text+s[s.index(end,a+len(start)):]
put('CMakeLists.txt','''cmake_minimum_required(VERSION 3.16)
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(darkforces)
''')
cfg=(d3/'sdkconfig.defaults').read_text().replace('CONFIG_COMPILER_OPTIMIZATION_PERF=y','CONFIG_COMPILER_OPTIMIZATION_SIZE=y')
put('sdkconfig.defaults',cfg+'''
CONFIG_ESP_TASK_WDT_EN=n
CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192
CONFIG_FATFS_FS_LOCK=32
CONFIG_FATFS_PER_FILE_CACHE=y
CONFIG_FREERTOS_THREAD_LOCAL_STORAGE_POINTERS=4
''')
for p in (src/'tfe').rglob('*'):
    if not p.is_file():continue
    data=p.read_bytes()
    if not probe:
        for mark in (b'// Memory diagnostics: what is still allocated', b'printf("[DarkForces] cutscene scene '):
            if mark in data:
                data=splice(data,mark,b'#endif',b'')
        if p.name=='log.cpp':
            data=data.replace(b'if (type >= LOG_COUNT',b'if (type == LOG_MSG || type >= LOG_COUNT')
    if p.name=='paths-posix.cpp':
        # The cabinet uses the stock archives. Search their RAM indexes first so
        # every texture, sound and sprite doesn't trigger multiple failed SD stats.
        a=data.index(b'// Search in the local search paths before local archives')
        b=data.index(b'// Then archives:',a)
        c=data.index(b'// Finally admit defeat.',b)
        data=data[:a]+data[b:c]+data[a:b]+data[c:]
    if p.name=='fileutil-posix.cpp':
        data=data.replace(b'dn = dirname(tmpbuf);', b"""char *slash = strrchr(tmpbuf,'/');
        if(slash) *slash=0;
        dn = slash ? tmpbuf : (char*)".";""").replace(b'fn = basename(tmpbuf);',b"""fn = strrchr(tmpbuf,'/');
        fn = fn ? fn+1 : tmpbuf;""")
    if probe and p.name=='agent.cpp':data=data.replace(b'DARKPILO.CFG',b'DFTEST01.CFG')
    if probe and p.name=='darkForcesMain.cpp':
        data=b'extern "C" void probe_mode(int);\n'+data.replace(b'switch (s_runGameState.state)',b'probe_mode(s_runGameState.state); switch (s_runGameState.state)')
    put('components/engine/'+p.relative_to(src).as_posix(),data)
for p in (src/'port').rglob('*'):
    if not p.is_file():continue
    s=p.read_text()
    if not probe:
        s=re.sub(r'(?m)^\s*printf\("\[DarkForces\] (?:4MB block: %p|engine buffers:).*?;$','',s)
    if p.name=='esp_alloc.cpp':
        # Static STL constructors run before FreeRTOS sets up thread-local storage.
        s=s.replace('if (t_scope > 0 && s_active)','if (s_active && t_scope > 0)')
    if p.name=='darkforces.cpp':
        s=s.replace('reset_frame_time();','')
        s=s.replace('box.gamepad_state()','box.gamepad_state(menuMode)').replace('updateInput(menuMode);','cabinet_status(menuMode,inMission);\n\tupdateInput(menuMode);')
        s=s.replace('#if !defined(EMU_SDK_CORE_BUILD)','#if 0')
        s=splice(s,'\tupdate_frame_time(frameTime);','\t// Cap the frame rate','')
        s=splice(s,'\t\t// SELECT + d-pad left/right','\t\t{ IADF_STRAFE_LT,','')
        s=s.replace('GamepadState::Button::LEFT,  CONTROLLER_BUTTON_DPAD_LEFT,  CONTROLLER_BUTTON_LEFTSHOULDER','GamepadState::Button::LEFT,  CONTROLLER_BUTTON_DPAD_LEFT,  CONTROLLER_BUTTON_UNKNOWN').replace('GamepadState::Button::RIGHT, CONTROLLER_BUTTON_DPAD_RIGHT, CONTROLLER_BUTTON_RIGHTSHOULDER','GamepadState::Button::RIGHT, CONTROLLER_BUTTON_DPAD_RIGHT, CONTROLLER_BUTTON_UNKNOWN')
        s=s.replace('if (s_touch.fireUpdates > 0) { s_touch.fireUpdates--; }','''setCtrl(CONTROLLER_BUTTON_LEFTSHOULDER,state.buttons & (1<<10));
            setCtrl(CONTROLLER_BUTTON_RIGHTSHOULDER,state.buttons & (1<<11));
            if (s_touch.fireUpdates > 0) { s_touch.fireUpdates--; }''')
    if p.name=='esp_audio.cpp':
        s=splice(s,'\t\t\t// Report how the music','\t\tif (s_silentAudioFrames','\t\t}\n')
        s=s.replace('#include "task.hpp"','')
        s=splice(s,'\tstatic std::unique_ptr<espp::Task>', '\t\tbool haveSfx', '''    static TaskHandle_t audioHandle;
    static void audioTask(void*) {
        TFE_Memory::DfAllocScope allocScope;
        for (;;) {
''')
        s=splice(s,'\t\tnextChunk +=', '\tbool init(','''        }
    }

''')
        s=s.replace('BoxEmu::get().play_audio(','''sound_stats((const int8_t*)s_sfxBuffer,s_midiBuffer,AUDIO_BUFFER_SIZE,haveSfx,haveMidi);
        BoxEmu::get().play_audio(''')
        s=splice(s,'\t\ts_task.reset();','\t\tTFE_System::logWrite(LOG_MSG, "Audio", "Audio initialized', '''        if (xTaskCreatePinnedToCore(audioTask,"df_audio",10240,nullptr,10,&audioHandle,0)!=pdPASS) abort();
''')
        s=s.replace('s_task.reset();','if(audioHandle) {vTaskDelete(audioHandle); audioHandle=nullptr;}')
    if p.name=='esp_thread.cpp':
        s=s.replace('&m_task, 1,','&m_task, 0,')
    put('components/engine/'+p.relative_to(src).as_posix(),s)
for p in ['src/pool_allocator.c','include/pool_allocator.h']:
    put('components/engine/'+Path(p).name,(box/'components/pool_allocator'/p).read_bytes())
put('components/engine/gamepad_state.hpp',(box/'components/box-emu/include/gamepad_state.hpp').read_bytes())
put('components/engine/box-emu.hpp','#include <cstring>\n'+(here/'box-emu.hpp').read_text())
put('components/engine/statistics.hpp','')
cm=(src/'sdk/CMakeLists.txt').read_text()
cm=cm[cm.index('set(T "'):cm.index('set_source_files_properties(')]
put('components/engine/CMakeLists.txt','set(P "\x24{CMAKE_CURRENT_LIST_DIR}")\n'+cm+'''
idf_component_register(SRCS \x24{sources} pool_allocator.c INCLUDE_DIRS . port/include tfe port/platform
 REQUIRES esp_timer esp_psram fatfs esp_system pthread)
set_source_files_properties(\x24{hot} PROPERTIES COMPILE_OPTIONS "-O2")
target_compile_definitions(\x24{COMPONENT_LIB} PRIVATE TFE_ESPBOX=1 TFE_ESPBOX_BASE_DIR="\\"/sdcard/roms/df/\\"" DARKFORCES_CORE_VERSION="\\"6e9a038\\"")
target_compile_options(\x24{COMPONENT_LIB} PRIVATE -Os -w -Wno-error -fno-strict-aliasing)
target_link_options(\x24{COMPONENT_LIB} INTERFACE -Wl,--wrap=free -Wl,--wrap=realloc)
add_custom_command(TARGET \x24{COMPONENT_LIB} POST_BUILD COMMAND \x24{CMAKE_OBJCOPY} --redefine-syms=\x24{P}/port/alloc_redirect.syms \x24<TARGET_FILE:\x24{COMPONENT_LIB}> VERBATIM)
'''.replace('="\\"','=\\"').replace('\\""','\\"'))
put('main/CMakeLists.txt','''idf_component_register(SRCS host.cpp panel.c board.c font8x8.c INCLUDE_DIRS .
 REQUIRES engine app_update esp_driver_spi esp_driver_gpio esp_driver_i2c esp_driver_i2s esp_driver_sdmmc fatfs sdmmc)
target_compile_options(\x24{COMPONENT_LIB} PRIVATE -Wno-error)
'''+('target_compile_definitions(\x24{COMPONENT_LIB} PRIVATE DF_PROBE=1)\n' if probe else ''))
for name in ['display_frame.h','font8x8.c','port/font8x8.h','port/boards.h']:
    put('main/'+Path(name).name,(d3/'main'/name).read_bytes())
s=(d3/'main/display.c').read_text()
s=splice(s,'#include "main.h"','#define STRIP_LINES','''#include "cab.h"
#include "boards.h"
#include "display_frame.h"
#include <string.h>
''')
s=s.replace('{0, 0, (rows - 1) >> 8, (rows - 1) & 0xFF}','{0, (240-rows)/2, 0, (240+rows)/2-1}')
s=s.replace('        __atomic_sub_fetch','        cabinet_frame_done();\n        __atomic_sub_fetch')
put('main/panel.c',s)
put('main/boards.h',splice((d3/'main/port/boards.h').read_text(),'#include "macros.h"','#define SCREEN_WIDTH',''))
for name in ['cab.h','host.cpp']:
    put('main/'+name,(here/name).read_text())
