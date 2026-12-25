#include "../../src/app/ui.h"
#include <cstdio>
#include <cstring>
static void save(LGFX_Sprite& s, const char* fn){ FILE*f=fopen(fn,"wb"); fprintf(f,"P6 240 320 255\n");
 for(int y=0;y<320;y++)for(int x=0;x<240;x++){auto c=s.readPixelRGB(x,y);fputc(c.R8(),f);fputc(c.G8(),f);fputc(c.B8(),f);} fclose(f);}
int main(){
 LGFX_Sprite s; s.setColorDepth(16); s.createSprite(240,320);
 UiModel m; strcpy(m.clock,"14:32"); m.clockValid=true; m.ha=2; m.wifi=true;
 m.co2=706; m.pm1=6.5; m.pm25=12.8; m.pm4=17.7; m.pm10=20.2; m.voc=100; m.nox=1; m.hcho=58; m.co=0; m.tC=25.2; m.rh=32.1; m.lux=35; m.tempF=true;
 m.in=true; strcpy(m.inSince,"08:52"); strcpy(m.doneAt,"17:10"); m.todaySec=5*3600+40*60; m.weekSec=29*3600+15*60; m.breaksSec=40*60; m.weeklyTargetH=40;
 m.claude5h=55; m.claudeWk=72; m.codex5h=0; m.codexWk=93; m.claude5hReset=1*3600+12*60; m.claudeWkReset=3*86400+4*3600; m.codex5hReset=4*3600+50*60; m.codexWkReset=7*86400; m.aiAgeSec=180;
 m.radarOk=true; m.present=true; m.radarState=2; m.radarCm=82; m.moveE=12; m.stillE=64; m.presenceMm=1500; m.stateForSec=3*3600+5*60;
 m.fw="0.6.0-ws"; strcpy(m.ssid,"Office-WiFi"); m.rssi=-52; m.haRttMs=48; m.sdOk=true; m.sdFreeMB=7579; m.uptimeSec=3*86400+4000; m.senOk=m.coOk=m.luxOk=true;
 const char* names[]={"Brightness","Auto-brightness","Dim when away","Temperature","Office start","Office end","Present within","Weekly target","Swap keys","Done"};
 const char* vals[]={"60 %","ON","ON","F","08:00","19:00","4.9 ft","40 h","OFF",""};
 m.setN=10; for(int i=0;i<10;i++){m.setName[i]=names[i]; strcpy(m.setVal[i],vals[i]);}
 char fn[64];
 for(int p=0;p<P_COUNT;p++){ m.page=p; uiDraw(s,m); snprintf(fn,64,"p%d.ppm",p); save(s,fn);}
 m.page=P_SETTINGS; m.setActive=true; m.setSel=6; m.setEditing=true; uiDraw(s,m); save(s,"p6.ppm");
 m.page=P_TIME; m.setActive=false; strcpy(m.toast,"CLOCKED IN\n09:12"); m.toastCol=0x3EAB; uiDraw(s,m); save(s,"p7.ppm");
 m.toast[0]=0; m.page=P_AIR; m.co2=1650; m.pm25=40; m.voc=180; m.hcho=NAN; m.tC=NAN; uiDraw(s,m); save(s,"p8.ppm");
 m.page=P_DESK; m.present=false; m.radarCm=290; m.radarState=1; uiDraw(s,m); save(s,"p9.ppm");
}
