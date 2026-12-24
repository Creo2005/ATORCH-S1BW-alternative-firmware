// What the ATORCH S1BW v220 firmware gives to the new screens: addresses of its functions and variables
typedef unsigned char u8;typedef signed char s8;typedef unsigned short u16;typedef short s16;typedef unsigned int u32;typedef int s32;
// Screenshot (shot.h): memory of the graph page of the factory firmware, which is never shown; build.py switches its calculation off
typedef struct{u32 on,s1,s2;int top,x0,x1,y1,x,y;u32 req;int ack;u32 bt,lost,sec,off,good,warn,next,calm,seen,wait;float kept,paid,from,at,rest;u32 ran,chip;volatile u32 prot_changed;void*tap;volatile u32 tap_on;u32 turn;}capture;
#define cap ((capture*)0x3CD0)
// While a strip of the screenshot is being drawn the values come from a copy, so that they stay the same in the whole picture
#define AT(a) ((u32)(a)+((u32)(a)<0x1000?*(volatile u32*)&cap->s1:(u32)(a)<0x4800?*(volatile u32*)&cap->s2:0))
#define B(a) (*(volatile u8*)AT(a))
#define H(a) (*(volatile u16*)AT(a))
#define W32(a) (*(volatile u32*)AT(a))
#define FL(a) (*(volatile float*)AT(a))
#define FN(a,t) ((t)(a))
#define fw_window FN(0x1E05E3E,void(*)(int,int,int,int))          // inclusive
#define fw_pixel FN(0x1E05E24,void(*)(u32))
#define lcd_fill FN(0x8EE2,void(*)(int,int,int,int,u32))            // x1, y1 exclusive
#define os_delay FN(0x106DB8,void(*)(int))                          // 10 ms ticks
#define app_status FN(0x1E0C99E,void(*)(int))                       // keys, measuring, protection, relay, module
#define settings_save FN(0x1E0481C,void(*)(int))
#define dp_enum FN(0x1E061C2,void(*)(int,int))                      // report to the module
#define dp_value FN(0x1E06186,void(*)(int,int))
#define start_screen FN(0x1E0913C,void(*)(void))
#define tuya_send FN(0x1E0608A,void(*)(int,int,int))
#define KEY_PLUS (!(*(volatile u32*)0x1E5004&1))                    // the key is held down
#define KEY_MINUS (!(*(volatile u32*)0x1E5104&0x200))
#define HOURLY ((volatile float*)0x4DC0)                            // kWh by the hour of the day
// state 0x4680
#define PAGE B(0x4689)
#define BACK B(0x469A)          // page to return to from the menu
#define KEY B(0x468B)           // 1 "+", 2 "+" long, 3 M, 4 M long, 5 "-", 6 "-" long
#define LANG B(0x468C)          // 0 Ukrainian (was Chinese), 1 English
#define ALWAYS B(0x4690)        // relay always on
#define TARIFF B(0x4691)
#define TARIFF_SET B(0x4692)
#define RELAY B(0x46A9)
#define WIFI B(0x46AA)          // 3 router, 4 cloud
#define RUN_MIN B(0x4693)
#define RUN_HOURS H(0x46CC)
#define EDIT B(0x4695)          // digit being changed on an old page
#define EDITED B(0x47D0)        // 1 after that, until the old page is redrawn
#define COST FL(0x4770)
#define HAVE_TIME B(0x4750)
#define HAVE_TIME2 B(0x4754)
#define STATUS_ARG B(0x47C0)
#define TIME_OK B(0x4835)       // test4: 3 = the time is known
// settings 0x8A0
#define MODE B(0x8A3)           // 0 auto, 1 on, 2 off
#define SOUND B(0x8A4)
#define PROTECT B(0x8B1)
#define CAL ((volatile u8*)AT(0x8F1)) // year month day hour minute second weekday(1..7)
#define VOLTS FL(0x948)
#define AMPS FL(0x94C)
#define WATTS FL(0x950)
#define KWH FL(0x954)
#define MAXV FL(0x90C)
#define MAXA FL(0x910)
#define MAXW FL(0x914)
#define MINV FL(0x918)
#define PRICE FL(0x8D0)         // the only price and the one of the first tier
#define HOURS(i) B(0x984+(i))   // day/night: where the four periods begin
#define PERIOD_AT(i) (0x988+4*(i))
#define TIER1 H(0x998)          // kWh
#define TIER2 H(0x99A)
#define parse_module FN(0x1E067E6,void(*)(void))                   // what the module has sent
#define measure_fw FN(0x1E0B4F4,void(*)(void))                         // relay output, readings, module, once a second the reports
#define backlight FN(0x1E036EE,void(*)(int))                        // 0..9
#define beep FN(0x1E04D10,void(*)(int))
#define dp_bool FN(0x1E0613E,void(*)(int,int))
#define zero_energy FN(0x1E04D42,void(*)(void))
#define wifi_reset FN(0x1E061F2,void(*)(void))
#define factory_settings FN(0x1E06206,void(*)(void))
#define lcd_cmd FN(0x1E05E0C,void(*)(int))
#define lcd_data FN(0x1E05E22,void(*)(int))
#define relay_pin_off() (*(volatile u32*)0x1E5100&=~1u)
#define FLIP B(0x4687)
#define JUMP B(0x468A)          // page to show again after PAGE = 0xEE
#define AUTO_RELAY B(0x474C)
#define LEFT_M B(0x469B)        // what is left of the timer
#define LEFT_H B(0x469C)
#define LEFT_S B(0x8A7)
#define PHASE B(0x4768)         // cycle: 1 = off, countdown: 1 = on
#define RESTART B(0x4760)       // the timer starts anew
#define COUNTDOWN W32(0x4780)   // DP9
#define POWER_ON B(0x46A5)      // relay after the mains comes back: 0 on, 1 off, 2 as it was
#define ALARM_PAGE B(0x4696)    // page before the alarm
#define ALARM_MODE B(0x4697)    // 1 + mode before the alarm, 4 = always on
#define SECONDS B(0x46A4)       // goes on every second, also without the clock
#define REASON B(0x4699)
#define RECOVER_S H(0x46D4)     // seconds until the relay is switched on again
#define DELAY FL(0x475C)
#define SLEEP_S B(0x8A1)        // standby after so many seconds, 0 = never
#define SLEEP_LEFT B(0x8A2)
#define SLEEP_STYLE B(0x8B4)    // 0 dim, 1 large digits, 2 screen off
#define SLEEP_LIGHT B(0x8AF)
#define BRIGHT B(0x8B2)
#define RECOVER B(0x8B0)        // minutes, 0 = by hand
#define A_WATTS H(0x8BA)        // page 3: below, minutes
#define A_MIN B(0x8A6)
#define B_WATTS H(0x8BC)        // page 4: above, hours
#define B_HOURS B(0x8A8)
#define DTEMP_MV H(0x46C6)
#define TRIM_V FL(0x8DC)
#define TRIM_A FL(0x8D4)
#define TRIM_W FL(0x8D8)
// the price of the empty second period of the day is never used: two bytes of it keep which smart page and which timer was chosen last
#define SEL_S B(0x98C)          // 3, 4
#define SEL_T B(0x98D)          // 5..8
// Bluetooth: the module and the radio belong to the firmware, here it is only allowed or not
#define FLAGS B(0x98F)          // kept with the settings
#define TIMED (FLAGS&1)         // 1 = the relay is on until the countdown of the module ends
#define WIFI_OFF (FLAGS>>1&1)   // 1 = the module has to keep its Wi-Fi off (datapoint 160)
#define set_timed(t) (FLAGS=(FLAGS&2)|(t))
#define set_wifi(on) (FLAGS=(FLAGS&1)|((on)?0:2))
#define RX_LEFT H(0x46DC)       // bytes of an unfinished frame of the module, they lie at RX_BUF
#define RX_BUF ((volatile u8*)0x3ECC)
#define BT_SET B(0x98E)         // 1 = on, kept with the settings like SEL_S
#define BT_READY (W32(0x4B60)!=0)      // the firmware has started it and has prepared the advertising
#define BT_LINK B(0x47D8)       // somebody is connected
#define ble_enable FN(0x1E02A5C,void(*)(int))                  // 0 also disconnects
#define bt_command FN(0x1E2B6BE,int(*)(u32,u32,void*))
#define report_group FN(0x1E06464,void(*)(int))                   // 1..5: all datapoints of the factory firmware
// BL0942. When it is silent or the sum is wrong the firmware goes on with the last good values for ever, and the protection sees nothing.
#define METER_SILENT (B(0x4688)==1&&B(0x47F8)!=1)      // the last answer was not good
// cap->off: no measuring. The values are 0 then and a dash is shown for them
static const u8 k_dash[]={0x96,0};
#define OR_DASH(b) (cap->off?k_dash:(b))
// memory of the DS1302, build20.py puts these two in front of the end of the code zone: the driver of test3 with the commands FE and FF
#define clock_get FN(0x1E45876,int(*)(u8*))                // time of the DS1302 in the order of CAL, 1 = it looks right
#define clock_charge FN(0x1E457E4,void(*)(void))
