#include <3ds.h>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
namespace {
bool edit(double& value,const char* hint){
    SwkbdState kbd{};char text[48]{},init[48]{};
    std::snprintf(init,sizeof init,"%.10g",value);
    swkbdInit(&kbd,SWKBD_TYPE_NORMAL,2,47);swkbdSetHintText(&kbd,hint);swkbdSetInitialText(&kbd,init);
    if(swkbdInputText(&kbd,text,sizeof text)!=SWKBD_BUTTON_CONFIRM)return false;
    char* end=nullptr;double x=std::strtod(text,&end);if(end==text||*end||!std::isfinite(x))return false;
    value=x;return true;
}
}
int main(){
    gfxInitDefault();PrintConsole top{},bottom{};consoleInit(GFX_TOP,&top);consoleInit(GFX_BOTTOM,&bottom);
    double a=0,b=0,result=0;unsigned op=0;bool valid=true,dirty=true;
    const char* ops[]={"+","-","x","/"};
    while(aptMainLoop()){
        hidScanInput();u32 keys=hidKeysDown();if(keys&(KEY_B|KEY_START))break;
        if(keys&KEY_X){edit(a,"First number");dirty=true;}
        if(keys&KEY_Y){edit(b,"Second number");dirty=true;}
        if(keys&KEY_DLEFT){op=(op+3)%4;dirty=true;}
        if(keys&KEY_DRIGHT){op=(op+1)%4;dirty=true;}
        if(keys&KEY_A){valid=op!=3||b!=0;if(valid){result=op==0?a+b:op==1?a-b:op==2?a*b:a/b;valid=std::isfinite(result);}dirty=true;}
        if(dirty){
            consoleSelect(&top);consoleClear();std::printf("SOLIS CALCULATOR\n\n%.10g %s %.10g\n\n",a,ops[op],b);
            if(valid)std::printf("Result: %.10g\n",result);else std::printf("Result undefined or too large.\n");
            consoleSelect(&bottom);consoleClear();std::printf("X: Edit first number\nY: Edit second number\nLeft / Right: Choose operation\nA: Calculate\nB / START: Exit\n\nOriginal Solis offline store demo.\n");
            dirty=false;
        }
        gspWaitForVBlank();gfxFlushBuffers();gfxSwapBuffers();
    }
    gfxExit();return 0;
}
