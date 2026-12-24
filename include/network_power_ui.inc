// Wi-Fi and Power screens. Standard Nintendo services only.
    void requestWifi(bool connect){
        if(safeMode_){network_.detail="Wi-Fi unavailable in recovery. Use System Settings.";dirty_=true;return;}
        if(wifiJob_.busy())return;
        if(startupPending_){network_.detail="Settings are still loading. Tap Refresh again.";dirty_=true;return;}
        wifiConnecting_=connect;
        if(!wifiJob_.begin(connect?connectSavedNetwork:readNetwork)){
            network_.detail="Wi-Fi worker unavailable. Try System Settings.";wifiConnecting_=false;
        }
        wifiRefresh_=0;dirty_=true;
    }
    void openWifi(){
        wifiOpen_=true;wifiSelection_=0;network_=NetworkReport{};wifiRefresh_=0;
        requestWifi(false);dirty_=true;
    }
    void serviceWifi(double dt){
        NetworkReport result;
        if(wifiJob_.take(result)){network_=std::move(result);wifiConnecting_=false;wifiRefresh_=0;if(wifiOpen_)dirty_=true;}
        if(!wifiOpen_||safeMode_||startupPending_||wifiJob_.busy())return;
        wifiRefresh_+=dt;
        if(wifiRefresh_>=15000)requestWifi(false);
    }
    void wifiAction(int item){
        if(item==3){wifiOpen_=false;dirty_=true;return;}
        if(item<0||item>2)return;
        wifiSelection_=item;
        if(item==0)requestWifi(true);
        else if(item==1)requestWifi(false);
        else {
            // New credentials are entered only in the system's own UI.
            if(transfer_.active()){network_.detail="Finish your file transfer before opening HOME.";return;}
            if(!aptIsHomeAllowed()||(envGetSystemRunFlags()&(RUNFLAG_APTREINIT|RUNFLAG_APTWORKAROUND))!=0){
                network_.detail="Exit to HOME and open System Settings.";return;
            }
            aptJumpToHomeMenu();
            wifiRefresh_=15000;
        }
        dirty_=true;
    }
    void inputWifi(u32 down){
        if(down&KEY_B){wifiAction(3);return;}
        if(down&KEY_DUP)wifiSelection_=std::max(0,wifiSelection_-1);
        if(down&KEY_DDOWN)wifiSelection_=std::min(2,wifiSelection_+1);
        if(down&KEY_A)wifiAction(wifiSelection_);
        if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);wifiAction(wifiHit(t.px,t.py));}
    }
    void topWifi(){
        shellBackdrop();status();
        label(14,44,"Wi-Fi",0.82f,p_.ink);
        rounded(12,82,376,79,10,p_.panel);
        icon(7,25,101,32,p_.accent,p_.panel);
        std::string connection=wifiJob_.busy()?(wifiConnecting_?"Connecting...":"Checking..."):network_.state==NetworkState::Connected?"Connected":network_.state==NetworkState::Disconnected?"Disconnected":"Unknown";
        label(70,91,connection,0.70f,p_.ink,307);
        label(70,121,network_.ssid.empty()?"Saved console networks":network_.ssid,0.53f,p_.muted,307);
        label(14,172,"2.4 GHz Wi-Fi only",0.57f,p_.accent,372);
        label(14,194,wifiJob_.busy()?"You can go back while this runs.":network_.detail,0.48f,p_.ink,372);
        label(14,218,"New networks: System Settings > Internet Settings",0.43f,p_.muted,372);
    }
    void bottomWifi(){
        label(10,6,"Network",0.62f,p_.ink);
        rounded(238,3,74,26,8,p_.panel);centered(238,3,74,26,"B  Back",0.48f,p_.ink);
        const char* names[]={"Connect saved Wi-Fi","Refresh status","Open HOME Menu"};
        for(int i=0;i<3;i++){int y=45+i*51;tile(8,y,304,46,wifiSelection_==i,9);centered(8,y,304,46,names[i],0.65f,p_.ink);}
        centered(8,205,304,30,"Add a network in Internet Settings",0.50f,p_.ink,2.f);
    }
    void openPower(){
        powerOpen_=true;powerSelection_=0;message_.clear();dirty_=true;
    }
    void powerAction(int item){
        if(item<0||item>1)return;
        if(item==0){powerOpen_=false;message_.clear();dirty_=true;return;}
        if(startupPending_||transfer_.active()){
            message_="Finish startup or active transfers first.";dirty_=true;return;
        }
        shutdownRequested_=true;running_=false;
    }
    void inputPower(u32 down){
        if(down&KEY_B){powerAction(0);return;}
        if(down&KEY_DLEFT)powerSelection_=0;
        if(down&KEY_DRIGHT)powerSelection_=1;
        if(down&KEY_A)powerAction(powerSelection_);
        if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);powerAction(powerHit(t.px,t.py));}
    }
    void topPower(){
        shellBackdrop();status();
        rounded(12,56,376,140,12,p_.panel);
        icon(8,182,68,36,p_.accent,p_.panel);
        centered(20,113,360,36,"Do you want to shut down?",0.72f,p_.ink);
        centered(20,152,360,26,"Solis will close before requesting power off.",0.47f,p_.muted);
        centered(12,208,376,26,message_.empty()?"Physical POWER opens the Nintendo power menu.":message_,0.46f,p_.ink);
    }
    void bottomPower(){
        centered(8,42,304,39,"Power off console",0.74f,p_.ink);
        centered(8,84,304,25,"Choose an option",0.50f,p_.muted);
        tile(8,126,146,58,powerSelection_==0,10);
        centered(8,126,146,58,"Cancel",0.68f,p_.ink);
        tile(166,126,146,58,powerSelection_==1,10);
        centered(166,126,146,58,"Shut down",0.68f,p_.ink);
        centered(8,205,304,28,"A  Confirm   /   B  Cancel",0.50f,p_.ink);
    }
