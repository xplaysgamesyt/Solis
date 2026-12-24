// Quick controls: App member implementations. Included within App.
    void openCollection(int tab){
        quick_=false;gameTab_=tab;gamesCursor_={};search_.clear();rebuildGames();
        switchPage(Page::Games);dirty_=true;
    }
    void togglePerformance(){
        lowPower_=!lowPower_;clearArtworkCache();intro_.snap(0);gamePulse_.snap(1);homeFocus_.snap(home_);saveToggle(PerformanceFile,lowPower_);dirty_=true;
    }
    void openQuick(){quick_=true;quickSelection_=QuickBrightness;message_.clear();dirty_=true;}
    void closeQuick(){quick_=false;message_.clear();dirty_=true;}
    void quickAction(int item,int value=-1){
        if(item==QuickCount){closeQuick();return;}
        if(item<0||item>=QuickCount)return;
        quickSelection_=item;
        if(item!=QuickFaves&&item!=QuickRecent&&item!=QuickMusic&&item!=QuickWifi&&item!=QuickPower&&!preferencesReady())return;
        switch(item){
            case QuickBrightness:
                if(safeMode_)message_="Brightness unavailable in recovery.";
                else setBrightness(value<0?(brightness_>=5?1:brightness_+1):value);
                break;
            case QuickVolume:if(value<0)toggleVolumeMode();else changeVolume(value);break;
            case QuickTheme:setTheme(!light_);break;
            case QuickPerformance:togglePerformance();break;
            case QuickFaves:openCollection(2);break;
            case QuickRecent:openCollection(3);break;
            case QuickStorage:
                if(safeMode_)message_="Storage check unavailable in recovery.";
                else {refreshStorage();message_=storageKnown_?"SD capacity refreshed.":"SD capacity unavailable.";}
                break;
            case QuickMusic:
                if(audio_.active()){audio_.togglePause();message_=audio_.paused()?"Music paused.":"Music resumed.";}
                else {closeQuick();setMediaTab(1);switchPage(Page::Media);}
                break;
            case QuickWifi:openWifi();break;
            case QuickPower:openPower();break;
            default:break;
        }
        dirty_=true;
    }
    void inputQuick(u32 down,u32 rep){
        if(down&(KEY_B|KEY_X)){closeQuick();return;}
        if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);auto hit=quickHit(t.px,t.py);quickAction(hit.item,hit.value);return;}
        if(down&KEY_A){quickAction(quickSelection_);return;}
        auto keys=down|rep;
        if(keys&(KEY_DUP|KEY_CPAD_UP))quickSelection_=quickSelection_>=QuickFaves?quickSelection_-2:quickSelection_>=QuickTheme?QuickVolume:QuickBrightness;
        if(keys&(KEY_DDOWN|KEY_CPAD_DOWN))quickSelection_=quickSelection_<QuickTheme?quickSelection_+1:(quickSelection_>=QuickWifi?quickSelection_:quickSelection_+2);
        int delta=(keys&(KEY_DRIGHT|KEY_CPAD_RIGHT)?1:0)-(keys&(KEY_DLEFT|KEY_CPAD_LEFT)?1:0);
        if(delta){
            if(quickSelection_==QuickBrightness)quickAction(QuickBrightness,std::clamp((brightness_?brightness_:3)+delta,1,5));
            else if(quickSelection_==QuickVolume)quickAction(QuickVolume,std::clamp(volume_.manual()+delta*5,0,100));
            else {int left=QuickTheme+((quickSelection_-QuickTheme)/2)*2;quickSelection_=std::clamp(quickSelection_+delta,left,left+1);}
        }
    }
    void topQuick(){
        status();label(14,48,"Quick controls",0.76f,p_.ink,365);
        rounded(12,83,182,74,10,p_.panel);rounded(206,83,182,74,10,p_.panel);
        label(22,91,"Battery",0.43f,p_.muted);
        label(22,110,battery_<0?"Unavailable":std::string(batteryExact_?"":"~")+std::to_string(battery_)+"%",0.78f,p_.ink,160);
        label(22,136,charging_?"Charging":batteryExact_?"Measured":battery_<0?"No reading":"Estimated",0.49f,p_.ink,160);
        label(216,91,"SD storage",0.43f,p_.muted);
        label(216,110,storageKnown_?formatSize(freeStorage_):"Not checked",0.64f,p_.ink,162);
        label(216,136,storageKnown_?"Free of "+formatSize(totalStorage_):"Tap Storage to check",0.46f,p_.ink,162);
        rounded(12,168,376,43,9,p_.panel);
        std::string title,detail;
        switch(quickSelection_){
            case QuickBrightness:title="Brightness";detail=brightness_?std::to_string(brightness_)+"/5":"System brightness";break;
            case QuickVolume:title=volume_.hardware()?"Console volume":"Media trim";detail=volumeValue()+" / Tap label to change mode";break;
            case QuickTheme:title="Appearance";detail=light_?"Light theme active":"Dark theme active";break;
            case QuickPerformance:title="Performance";detail=lowPower_?"Fast / fewer artwork loads":"Balanced / full artwork";break;
            case QuickFaves:title="Favourites";detail=std::to_string(favorites_.size())+" saved titles";break;
            case QuickRecent:title="Recent";detail=std::to_string(recent_.size())+" recorded launches";break;
            case QuickStorage:title="SD storage";detail="Tap to check available capacity";break;
            case QuickMusic:title=audio_.active()?(audio_.paused()?"Music paused":"Now playing"):"Nothing playing";detail=audio_.active()?volumeSummary():"Tap Music to open your library";break;
            case QuickWifi:title="Wi-Fi";detail="See status and connect to saved networks";break;
            case QuickPower:title="Power";detail="Open shutdown confirmation";break;
        }
        label(23,173,title,0.63f,p_.ink,350);
        label(23,192,detail,0.49f,p_.ink,350);
        label(12,222,message_.empty()?"D-pad / A: change     B: close":message_,0.45f,p_.ink,376);
    }
    void bottomQuick(){
        label(10,6,"Controls",0.62f,p_.ink);
        rounded(238,3,74,26,8,p_.panel);centered(238,3,74,26,"B  Back",0.44f,p_.ink);
        for(int i=0;i<2;++i){
            int y=32+i*40;tile(8,y,304,36,i==quickSelection_,9);
            label(17,y+2,i==0?"Brightness":volume_.hardware()?"Console volume":"Media trim",0.53f,p_.ink,134);
            label(17,y+18,i==0?(brightness_?std::to_string(brightness_)+"/5":"System"):volumeValue(),0.48f,p_.ink,130);
            if(i==0){for(int j=0;j<5;++j){rounded(157+j*30,y+11,25,14,5,brightness_>=j+1?p_.accent:p_.border);}}
            else {
                int v=volume_.displayPercent();rounded(156,y+16,148,4,2,p_.border);
                if(v>=0){if(v)rounded(156,y+16,148.f*v/100,4,2,p_.accent);circle(156+148.f*v/100,y+18,6,p_.accent);}
            }
        }
        std::string names[]={light_?"Light theme":"Dark theme",lowPower_?"Fast mode":"Balanced","Favourites","Recent","Storage",audio_.active()?(audio_.paused()?"Resume music":"Pause music"):"Music","Wi-Fi","Power"};
        for(int i=0;i<8;++i){
            int x=8+(i%2)*156,y=112+(i/2)*32;
            tile(x,y,148,29,quickSelection_==QuickTheme+i,8);
            centered(x,y,148,29,names[i],0.59f,p_.ink,3.f);
        }
    }
