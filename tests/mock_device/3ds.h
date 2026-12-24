// Host-only declarations matching the libctru APIs used by DeviceMonitor.
// This is NOT a native SDK or an emulator.
#pragma once
#include <cstdint>
#include <cstddef>
using u8=std::uint8_t;
using s64=std::int64_t;
using Result=std::int32_t;
struct MockThread;
using Thread=MockThread*;
#define R_SUCCEEDED(x) ((x)>=0)
#define R_FAILED(x) ((x)<0)
Thread threadCreate(void(*entry)(void*),void*,std::size_t,int,int,bool);
Result threadJoin(Thread,s64);
void threadFree(Thread);
void threadDetach(Thread);
void svcSleepThread(s64);
void srvSetBlockingPolicy(bool);
Result cfguInit();
void cfguExit();
Result CFGU_GetSystemModel(u8*);
Result HIDUSER_GetSoundVolume(u8*);
// Camera API mock types/constants (values are test-only).
using u16=std::uint16_t;
using u32=std::uint32_t;
using s16=std::int16_t;
using s32=std::int32_t;
using Handle=std::uint32_t;
constexpr u32 PORT_CAM1=1,SELECT_NONE=0,SELECT_IN1=1,SELECT_OUT1=2, SIZE_VGA=3,SIZE_QVGA=4,CONTEXT_A=5,OUTPUT_RGB_565=6,FRAME_RATE_15_TO_5=7,SHUTTER_SOUND_TYPE_NORMAL=8;
Result camInit();
void camExit();
Result CAMU_SetSize(u32,u32,u32);
Result CAMU_SetOutputFormat(u32,u32,u32);
Result CAMU_SetFrameRate(u32,u32);
Result CAMU_SetAutoExposure(u32,bool);
Result CAMU_SetAutoWhiteBalance(u32,bool);
Result CAMU_SetNoiseFilter(u32,bool);
Result CAMU_Activate(u32);
Result CAMU_SetTrimming(u32,bool);
Result CAMU_GetMaxBytes(u32*,s16,s16);
Result CAMU_SetTransferBytes(u32,u32,s16,s16);
Result CAMU_GetBufferErrorInterruptEvent(Handle*,u32);
Result CAMU_ClearBuffer(u32);
Result CAMU_SetReceiving(Handle*,void*,u32,u32,s16);
Result CAMU_StartCapture(u32);
Result CAMU_StopCapture(u32);
Result CAMU_IsBusy(bool*,u32);
Result CAMU_PlayShutterSound(u32);
Result svcCloseHandle(Handle);
Result svcClearEvent(Handle);
Result svcWaitSynchronizationN(s32*,const Handle*,s32,bool,s64);
Result GSPGPU_FlushDataCache(const void*,u32);
Result GSPGPU_InvalidateDataCache(const void*,u32);
void* linearAlloc(std::size_t);
void linearFree(void*);
// Access-point service mock declarations.
struct acuConfig { unsigned char data[512]; };
constexpr u32 RESET_ONESHOT=0;
Result acInit();
void acExit();
Result ACU_GetStatus(u32*);
Result ACU_GetSSIDLength(u32*);
Result ACU_GetSSID(char*);
Result ACU_CreateDefaultConfig(acuConfig*);
Result ACU_ConnectAsync(const acuConfig*,Handle);
Result svcCreateEvent(Handle*,u32);
Result svcWaitSynchronization(Handle,s64);
