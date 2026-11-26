/*
 * pd_sdk_extra_pc.c - NitroSDK functions the Diamond/Pearl code (C or
 * translated asm) calls that the PC Nitro layer taken from HeartGold did
 * not need: GBA slot, data cache, microphone, power management, PXI,
 * threads, a few wireless calls. Hardware the PC does not have answers
 * "absent" or "not available"; caches and PXI have nothing to do.
 */
#include "nitro_pc.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* ---- GBA slot (Pal Park migration, Ruby/Sapphire detection): empty slot */
BOOL CTRDG_CpuCopy8(const void *src, void *dest, u32 size) { (void)src; (void)dest; (void)size; return FALSE; }
BOOL CTRDG_CpuCopy16(const void *src, void *dest, u32 size) { (void)src; (void)dest; (void)size; return FALSE; }
BOOL CTRDG_CpuCopy32(const void *src, void *dest, u32 size) { (void)src; (void)dest; (void)size; return FALSE; }
void CTRDG_Enable(BOOL enable) { (void)enable; }
u32 CTRDG_GetAgbGameCode(void) { return 0; }
u16 CTRDG_GetAgbMakerCode(void) { return 0; }
u16 CTRDG_IdentifyAgbBackup(CTRDGBackupType type) { (void)type; return 1; }
void CTRDG_Init(void) {}
BOOL CTRDG_IsAgbCartridge(void) { return FALSE; }
BOOL CTRDG_IsExisting(void) { return FALSE; }
BOOL CTRDG_IsPulledOut(void) { return FALSE; }
BOOL CTRDG_Read32(const u32 *address, u32 *rdata) { (void)address; *rdata = 0; return FALSE; }
u16 CTRDG_ReadAgbFlash(u16 sec, u32 offset, u8 *dst, u32 size) { (void)sec; (void)offset; (void)dst; (void)size; return 1; }
void CTRDG_TerminateForPulledOut(void) {}
void CTRDG_WriteAndVerifyAgbFlashAsync(u16 sec, u8 *src, u32 size, void (*callback)(void *)) {
    (void)sec; (void)src; (void)size; (void)callback;
}

/* ---- data cache: the host keeps memory coherent */
void DC_FlushRange(const void *startAddr, u32 nBytes) { (void)startAddr; (void)nBytes; }
void DC_InvalidateRange(void *startAddr, u32 nBytes) { (void)startAddr; (void)nBytes; }
void DC_StoreRange(void *startAddr, u32 nBytes) { (void)startAddr; (void)nBytes; }
void DC_WaitWriteBufferEmpty(void) {}

/* ---- microphone: silence */
static u8 s_mic_silence[2];
void MIC_Init(void) {}
void *MIC_GetLastSamplingAddress(void) { return s_mic_silence; }
int MIC_StartAutoSamplingAsync(void *param, void (*callback)(int, void *), void *arg) {
    (void)param; (void)callback; (void)arg;
    return 3;   /* MIC_RESULT_ILLEGAL_STATUS: the game then skips the microphone */
}
int MIC_StopAutoSampling(void) { return 0; }
int MIC_StartAutoSampling(struct MIC_SamplingData *param) { (void)param; return 3; }
int MIC_DoSamplingAsync(int type, int buf, int callback, int arg) {
    (void)type; (void)buf; (void)callback; (void)arg;
    return 3;
}

/* ---- online-only code (CPS, WCM) refers to these */
OSThreadInfo OSi_ThreadInfo;
void OS_IrqHandler(void) {}
void *WM_GetSharedDataAddress(void *dsInfo, void *receiveBuf, u16 aid) { (void)dsInfo; (void)receiveBuf; (void)aid; return NULL; }
/* crt0 callback the Wi-Fi overlay hands to the SDK */
void _start_AutoloadDoneCallback(void *argv[]) { (void)argv; }

/* ---- power management */
void PM_Init(void) {}
void PM_SetAmp(int gain) { (void)gain; }
void PM_SetAmpGain(int gain) { (void)gain; }
u32 PM_SetLCDPower(u32 sw) { (void)sw; return TRUE; }
u32 PM_GetLEDPattern(u32 *pattern) { if (pattern) *pattern = 0; return 0; }
u32 PMi_SendLEDPatternCommand(u32 pattern) { (void)pattern; return 0; }
void PM_AppendPostSleepCallback(void *info) { (void)info; }
void PM_PrependPreSleepCallback(void *info) { (void)info; }
void PM_DeletePostSleepCallback(void *info) { (void)info; }
void PM_DeletePreSleepCallback(void *info) { (void)info; }

/* ---- PXI (ARM7 messages): the ARM7 side is the PC layer itself */
void PXI_Init(void) {}
BOOL PXI_IsCallbackReady(s32 fifotag, PXIProc proc) { (void)fifotag; (void)proc; return TRUE; }
s32 PXI_SendWordByFifo(s32 fifotag, u32 data, BOOL err) { (void)fifotag; (void)data; (void)err; return 0; }
void PXI_SetFifoRecvCallback(s32 fifotag, PXIFifoCallback callback) { (void)fifotag; (void)callback; }

/* ---- touch panel */
u32 TP_CheckError(u32 type) { (void)type; return 0; }

/* ---- threads: the game runs on one host thread (os_extra_pc.c) */
void OS_DestroyThread(OSThread *thread) { (void)thread; }
u32 OS_DisableScheduler(void) { return 0; }
u32 OS_EnableScheduler(void) { return 0; }
void OS_ExitThread(void) {}
u32 OS_GetThreadPriority(const OSThread *thread) { (void)thread; return 16; }
BOOL OS_SetThreadPriority(OSThread *thread, u32 prio) { (void)thread; (void)prio; return TRUE; }
void OS_RescheduleThread(void) {}
void OS_SleepThread(OSThreadQueue *queue) { (void)queue; }
void OS_WakeupThread(OSThreadQueue *queue) { (void)queue; }
void OS_YieldThread(void) {}
void OS_SpinWait(u32 cycles) { (void)cycles; }
BOOL OS_TryLockMutex(OSMutex *mutex) { (void)mutex; return TRUE; }
BOOL OS_ReadMessage(OSMessageQueue *mq, OSMessage *msg, s32 flags) {
    (void)flags;
    if (mq->usedCount == 0) {
        return FALSE;
    }
    if (msg != NULL) {
        *msg = mq->msgArray[mq->firstIndex];
    }
    return TRUE;
}
void OSi_ReferSymbol(void *symbol) { (void)symbol; }
BOOL OSi_TryLockVram(u16 bank, u16 lockId) { (void)bank; (void)lockId; return TRUE; }

s32 OS_SNPrintf(s8 *buffer, s32 bufsz, const s8 *format, ...) {
    va_list va;
    va_start(va, format);
    int n = vsnprintf((char *)buffer, (size_t)bufsz, (const char *)format, va);
    va_end(va);
    return n;
}

/* ---- sound */
u32 SND_GetPlayerTickCounter(u32 playerId) { (void)playerId; return 0; }
void SND_SetupCapture(s32 capture, s32 format, void *bufferPtr, u32 length, BOOL loopFlag, s32 in, s32 out) {
    (void)capture; (void)format; (void)bufferPtr; (void)length; (void)loopFlag; (void)in; (void)out;
}

/* ---- file system: archives opened from a raw ROM image (not used offline) */
BOOL FS_OpenFileDirect(FSFile *p_file, FSArchive *p_arc, u32 image_top, u32 image_bottom, u32 file_index) {
    (void)p_file; (void)p_arc; (void)image_top; (void)image_bottom; (void)file_index;
    return FALSE;
}

/* ---- wireless calls the empty radio of wm_pc.c does not cover */
#define WM_UNAVAILABLE 4   /* WM_ERRCODE_WM_DISABLE */
int WM_Init(void *buffer, u16 dmaNo) { (void)buffer; (void)dmaNo; return WM_UNAVAILABLE; }
int WM_Enable(void *callback) { (void)callback; return WM_UNAVAILABLE; }
int WM_Disable(void *callback) { (void)callback; return WM_UNAVAILABLE; }
int WM_PowerOn(void *callback) { (void)callback; return WM_UNAVAILABLE; }
int WM_PowerOff(void *callback) { (void)callback; return WM_UNAVAILABLE; }
int WM_Finish(void) { return WM_UNAVAILABLE; }
int WM_ReadStatus(void *statusBuf) { (void)statusBuf; return WM_UNAVAILABLE; }
int WM_StartDCF(void *callback, void *recvBuf, u16 recvBufSize) { (void)callback; (void)recvBuf; (void)recvBufSize; return WM_UNAVAILABLE; }
int WM_SetDCFData(void *callback, const u16 *destAdr, const u16 *sendData, u16 sendDataSize) {
    (void)callback; (void)destAdr; (void)sendData; (void)sendDataSize; return WM_UNAVAILABLE;
}
int WM_EndDCF(void *callback) { (void)callback; return WM_UNAVAILABLE; }
int WM_SetWEPKey(void *callback, u16 wepmode, const u16 *wepkey) { (void)callback; (void)wepmode; (void)wepkey; return WM_UNAVAILABLE; }
int WM_SetWEPKeyEx(void *callback, u16 wepmode, u16 wepkeyid, const u8 *wepkey) {
    (void)callback; (void)wepmode; (void)wepkeyid; (void)wepkey; return WM_UNAVAILABLE;
}
int WM_SetBeaconIndication(void *callback, u16 flag) { (void)callback; (void)flag; return WM_UNAVAILABLE; }
int WM_StartScanEx(void *callback, const void *param) { (void)callback; (void)param; return WM_UNAVAILABLE; }
int WM_StartMPEx(void *callback, u16 *recvBuf, u16 recvBufSize, u16 *sendBuf, u16 sendBufSize, u16 mpFreq,
                 u16 defaultRetryCount, BOOL minPollBmpMode, BOOL singlePacketMode, BOOL fixFreqMode, BOOL ignoreFatalError) {
    (void)callback; (void)recvBuf; (void)recvBufSize; (void)sendBuf; (void)sendBufSize; (void)mpFreq;
    (void)defaultRetryCount; (void)minPollBmpMode; (void)singlePacketMode; (void)fixFreqMode; (void)ignoreFatalError;
    return WM_UNAVAILABLE;
}
int WMi_StartParentEx(void *callback, int powerSave) { (void)callback; (void)powerSave; return WM_UNAVAILABLE; }
int WM_StartDataSharing(void *dsInfo, u16 port, u16 aidBitmap, u16 dataLength, BOOL doubleMode) {
    (void)dsInfo; (void)port; (void)aidBitmap; (void)dataLength; (void)doubleMode; return WM_UNAVAILABLE;
}
int WM_StepDataSharing(void *dsInfo, const u16 *sendData, void *receiveData) { (void)dsInfo; (void)sendData; (void)receiveData; return WM_UNAVAILABLE; }
int WM_StartKeySharing(void *buf, u16 port) { (void)buf; (void)port; return WM_UNAVAILABLE; }
int WM_EndKeySharing(void *buf) { (void)buf; return WM_UNAVAILABLE; }
void *WM_ReadMPData(const void *header, u16 aid) { (void)header; (void)aid; return NULL; }
void *WM_GetOtherElements(void *bssDesc) { (void)bssDesc; return NULL; }
