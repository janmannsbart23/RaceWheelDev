/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

#include <cstdio>
// Host test of the page selection (encoder 0x205 / SimHub 0x211 / NVS): tests/host/build.sh
#include "Telemetry.hpp"
static int fails;
static void f(uint32_t id, uint8_t v, int idx) { uint8_t b[8]={0}; b[idx]=v; Telemetry_OnFrame(id,b,8,0); }
static void expect(int want, const char*w){ dash_data_t d; Telemetry_Snapshot(&d,0); if(d.page!=want){printf("FAIL %s: %d != %d\n",w,d.page,want);fails++;} else printf("ok   %s -> %d\n",w,d.page);}
int main(){
 Telemetry_RestorePage(5,255); expect(5,"restore");
 f(0x205,1,6); expect(5,"first encoder value = reference only");
 f(0x211,255,0); expect(5,"SimHub 'wheel' unchanged");
 f(0x211,3,0); expect(3,"SimHub selects 3");
 f(0x211,3,0); expect(3,"SimHub repeats 3");
 f(0x205,2,6); expect(2,"encoder turns to 2");
 f(0x211,3,0); expect(2,"SimHub keeps sending 3 -> encoder stays");
 f(0x211,7,0); expect(7,"SimHub selects 7");
 f(0x211,255,0); expect(7,"SimHub to wheel -> stays");
 f(0x205,9,6); expect(7,"invalid encoder page");
 uint8_t p,h; bool r=Telemetry_TakePageToSave(&p,&h); printf("save %d page %d hub %d\n",r,p,h);
 /* Limiter: old script (only blinking bit 0) -> held; new script (bit 2) -> direct */
 dash_data_t d; uint8_t s[8]={0};
 s[4]=0x01; Telemetry_OnFrame(0x201,s,8,1000); Telemetry_Snapshot(&d,1000); if(!d.limiter){puts("FAIL limiter an");fails++;}
 s[4]=0x00; Telemetry_OnFrame(0x201,s,8,1250); Telemetry_Snapshot(&d,1250); if(!d.limiter){puts("FAIL limiter blinks -> stays on");fails++;}
 Telemetry_Snapshot(&d,2000); if(d.limiter){puts("FAIL limiter off after hold time");fails++;}
 s[4]=0x04; Telemetry_OnFrame(0x201,s,8,3000); Telemetry_Snapshot(&d,3000); if(!d.limiter){puts("FAIL bit2 an");fails++;}
 s[4]=0x01; Telemetry_OnFrame(0x201,s,8,3100); Telemetry_Snapshot(&d,3100); if(d.limiter){puts("FAIL bit2 off despite bit0");fails++;}
 puts(fails?"Limiter: FAIL":"ok   limiter (blinking bit 0 / steady bit 2)");
 /* firmware update status 0x230/0x231 from the wheel ESP */
 int uf=fails;
 uint8_t u[8]={5,4,57,0,0,62,0,38}; Telemetry_OnFrame(0x230,u,8,10000);
 uint8_t v[8]={5,2,3,0,2,4,0,0}; Telemetry_OnFrame(0x231,v,8,10000);
 Telemetry_Snapshot(&d,10500);
 if(d.upd_target!=5||d.upd_phase!=4||d.upd_percent!=57||d.upd_kbps10!=62||d.upd_seconds_left!=38){puts("FAIL 0x230");fails++;}
 if(d.upd_old_version!=0x020300||d.upd_new_version!=0x020400){puts("FAIL 0x231");fails++;}
 Telemetry_Snapshot(&d,13100); if(d.upd_phase!=0){puts("FAIL update screen off without 0x230");fails++;}
 uint8_t e[8]={6,2,0,0,0,0,0xFF,0xFF}; Telemetry_OnFrame(0x230,e,8,20000);
 Telemetry_Snapshot(&d,120000); if(d.upd_phase!=2||d.upd_old_version!=0){puts("FAIL ESP in bootloader held");fails++;}
 Telemetry_Snapshot(&d,200001); if(d.upd_phase!=2){puts("FAIL ESP update longer than 3 min held");fails++;}
 Telemetry_Snapshot(&d,20000+900001); if(d.upd_phase!=0){puts("FAIL ESP hold ends");fails++;}
 /* ESP back (0x201) without a result: off after 10 s */
 Telemetry_OnFrame(0x230,e,8,1000000); uint8_t st[8]={0}; Telemetry_OnFrame(0x201,st,8,1005000);
 Telemetry_Snapshot(&d,1005000); if(d.upd_phase!=2){puts("FAIL ESP back: still held");fails++;}
 Telemetry_OnFrame(0x201,st,8,1010500); Telemetry_Snapshot(&d,1010500); if(d.upd_phase!=0){puts("FAIL ESP back: off after 10 s");fails++;}
 uint8_t i0[8]={6,0,0,0,0,0,0xFF,0xFF}; Telemetry_OnFrame(0x230,e,8,300000); Telemetry_OnFrame(0x230,i0,8,300100);
 Telemetry_Snapshot(&d,300100); if(d.upd_phase!=0){puts("FAIL IDLE frame");fails++;}
 puts(fails!=uf?"Update: FAIL":"ok   update status 0x230/0x231");
 /* clutch: 0x199 present, 0x19A/0x19C live values, 0x200 encoder/push, 0x19B queue */
 int cf=fails;
 uint8_t a1[8]={30,70}; Telemetry_OnFrame(0x199,a1,8,400000);
 uint8_t lv[8]={0x0A,0xDC,0x0A,0xE6,12,0xFF,0x01,2}; Telemetry_OnFrame(0x19A,lv,8,400000);
 uint8_t cl[8]={0x0A,0xDC,0x08,0x8E,0,0,0,0}; Telemetry_OnFrame(0x19C,cl,8,400000);
 uint8_t en[8]={127,127,127,127,130,0,127,0x04}; Telemetry_OnFrame(0x200,en,8,400000);   /* left encoder + its push */
 en[4]=125; en[7]=0x01; Telemetry_OnFrame(0x200,en,8,400010);   /* right push does not count */
 Telemetry_Snapshot(&d,400100);
 if(!d.clutch_present||d.clutch_right_pct!=30||d.clutch_left_pct!=70){puts("FAIL 0x199");fails++;}
 if(!d.clutch_live_ok||d.clutch_raw[0]!=2780||d.clutch_raw[1]!=2790||d.clutch_cal_pct[0]!=12||d.clutch_cal_pct[1]!=0xFF||d.clutch_flags!=1||d.clutch_deadzone!=2){puts("FAIL 0x19A");fails++;}
 if(d.clutch_released[0]!=2780||d.clutch_pulled[0]!=2190||d.clutch_released[1]!=0){puts("FAIL 0x19C");fails++;}
 if(d.enc_count!=1||d.enc_push){printf("FAIL 0x200 encoder %u\n",d.enc_count);fails++;}
 Telemetry_Snapshot(&d,400500); if(d.clutch_live_ok||!d.clutch_present){puts("FAIL clutch timeouts");fails++;}
 Telemetry_Snapshot(&d,401500); if(d.clutch_present){puts("FAIL 0x199 timeout");fails++;}
 ui_clutch_cmd(2,1,1,0x0890); uint8_t q[8]; 
 if(!Telemetry_TakeClutchCmd(q)||q[0]!=2||q[1]!=1||q[2]!=1||q[3]!=0x08||q[4]!=0x90||q[5]!=0){puts("FAIL 0x19B queue");fails++;}
 if(Telemetry_TakeClutchCmd(q)){puts("FAIL 0x19B queue empty");fails++;}
 for(int i=0;i<40;i++) ui_clutch_cmd(1,0,0,0);
 int n=0; while(Telemetry_TakeClutchCmd(q)) n++; if(n!=15){printf("FAIL queue full %d\n",n);fails++;}
 puts(fails!=cf?"Clutch: FAIL":"ok   clutch frames 0x199/0x19A/0x19C/0x200, queue 0x19B");
 /* 1.8.0: encoder sums + push bits (button test), 0x19D buttons, 0x232 wheel ESP status, STM32 heartbeat, 0x205 counter */
 int tf=fails;
 Telemetry_Snapshot(&d,402000); int16_t s0=d.enc_sum[0], s6=d.enc_sum[6]; uint16_t ps=d.pedal_seq;
 uint8_t e2[8]={129,127,127,127,127,3,124,0x05}; Telemetry_OnFrame(0x200,e2,8,402000);
 uint8_t bt[5]={0x02,0x00,0x00,0x01,0x01}; Telemetry_OnFrame(0x19D,bt,5,402000);
 uint8_t ws[8]={1,6,2,0,7,42,0x01,0x2C}; Telemetry_OnFrame(0x232,ws,8,402000);
 uint8_t hb[8]={0,0x00,0,0,1,4,2,0}; Telemetry_OnFrame(0x1144F501,hb,8,402000);
 uint8_t t4[8]={0,0,0,0,55,20,0,0}; Telemetry_OnFrame(0x205,t4,8,402000); Telemetry_OnFrame(0x205,t4,8,402010);
 Telemetry_Snapshot(&d,402100);
 if((int16_t)(d.enc_sum[0]-s0)!=2||(int16_t)(d.enc_sum[6]-s6)!=-3||d.enc_push_bits!=0x05||d.mode!=3){puts("FAIL button test 0x200");fails++;}
 if(!d.buttons_ok||d.buttons!=((1ull<<1)|(1ull<<24)|(1ull<<32))){puts("FAIL 0x19D");fails++;}
 if(!d.esp_info_ok||d.esp_version!=0x010602||d.esp_tx_fail_pm!=7||d.esp_rx_rate!=42||d.esp_uptime_min!=300){puts("FAIL 0x232");fails++;}
 if(!d.stm_ok||d.stm_boot||d.stm_version!=0x010402){puts("FAIL STM32 heartbeat");fails++;}
 if((uint16_t)(d.pedal_seq-ps)!=2||d.throttle!=55||d.brake!=20){puts("FAIL 0x205 counter");fails++;}
 hb[1]=0x10; Telemetry_OnFrame(0x1144F501,hb,8,402200); Telemetry_Snapshot(&d,402300); if(!d.stm_boot){puts("FAIL bootloader bit");fails++;}
 if(d.stm_nr!=1||!(d.hb_seen&(1u<<5))){puts("FAIL heartbeat nr/seen");fails++;}
 hb[1]=0; hb[6]=3; Telemetry_OnFrame(0x1144F502,hb,8,402400); Telemetry_Snapshot(&d,402500);   /* other device number (1.8.1) */
 if(!d.stm_ok||d.stm_nr!=2||d.stm_version!=0x010403){puts("FAIL heartbeat device number 2");fails++;}
 uint8_t dh[8]={0,0,0,0,1,8,0,0}; Telemetry_OnFrame(0x1144F801,dh,8,402500); Telemetry_Snapshot(&d,402600);
 if(d.stm_version!=0x010403||!(d.hb_seen&(1u<<8))){puts("FAIL display heartbeat is not the STM32");fails++;}
 Telemetry_Snapshot(&d,406000); if(d.buttons_ok||d.esp_info_ok||d.stm_ok){puts("FAIL info timeouts");fails++;}
 uint8_t e7[7]={127,127,127,127,127,0,127}; Telemetry_OnFrame(0x200,e7,7,406000); Telemetry_Snapshot(&d,406010);
 if(d.enc_push_bits!=0){puts("FAIL 0x200 with 7 bytes");fails++;}
 puts(fails!=tf?"Info/test: FAIL":"ok   button test 0x200/0x19D, info 0x232 + STM32 heartbeat, pedal counter 0x205");
 /* race info 0x20E: gaps 1/100 s, session time, laps (big endian), timeout */
 int rf=fails;
 Telemetry_Snapshot(&d,500000); if(d.race_info_ok){puts("FAIL 0x20E ok without frame");fails++;}
 uint8_t ri[8]={0x00,0x57,0xFF,0xFF,0x05,0x91,0xFF,0}; Telemetry_OnFrame(0x20E,ri,8,500000);
 Telemetry_Snapshot(&d,500100);
 if(!d.race_info_ok||d.gap_ahead_cs!=87||d.gap_behind_cs!=DASH_GAP_NONE||d.session_left_s!=1425||d.session_laps_left!=DASH_LAPS_NONE){puts("FAIL 0x20E values");fails++;}
 Telemetry_Snapshot(&d,500000+TELEMETRY_RACE_INFO_TIMEOUT_MS); if(d.race_info_ok){puts("FAIL 0x20E timeout");fails++;}
 puts(fails!=rf?"Race info: FAIL":"ok   race info 0x20E (gaps, session time, laps, timeout)");
 return fails;
}
