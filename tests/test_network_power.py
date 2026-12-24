from pathlib import Path
main=Path("source/main.cpp").read_text()
ui=Path("include/network_power_ui.inc").read_text()
network=Path("source/network.cpp").read_text()
assert "wifiJob_.begin(connect?connectSavedNetwork:readNetwork)" in ui
assert "ACU_" not in main and "ACU_" not in ui
assert "ACU_ConnectAsync" in network and "ACU_GetSSID" in network
assert "Password" not in network and "ACU_Set" not in network and "ac:i" not in network
assert "Page::Games&&(down&(KEY_L|KEY_R))" in main and "move(delta*gameVisible())" in main
assert "switchPage(static_cast<Page>((static_cast<int>(page_)" not in main
assert "powerSelection_=0" in ui and "shutdownRequested_=true;running_=false" in ui
assert "if(powerOpen_){inputPower(down);return;}" in main
assert "if(clean&&ultra::serviceAvailable(" in main
assert main.index("C2D_Fini();C3D_Fini();\n    if(target") < main.index("PTMSYSM_ShutdownAsync")
assert "aptSetHomeAllowed(" not in main+ui and "aptIsHomeAllowed()" in ui
print("PASS: async Wi-Fi, touch-only dock, positive shutdown confirmation, native fallback and safe cleanup")
