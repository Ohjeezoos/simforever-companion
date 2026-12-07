/* PvP fight recording on Windows. Off until the player turns it on.
 *
 * While WoW Forever's window exists the recorder keeps a replay buffer: the
 * window is captured with Windows Graphics Capture (Desktop Duplication of the
 * game's monitor only while the game is in front, if that is unavailable),
 * the centre 16:9 of the client area is cropped and converted to NV12 on the
 * GPU, encoded once with Media Foundation (HEVC on the hardware encoder, then
 * H.264, then software H.264) and split at keyframes into short MP4 segments
 * in a temp folder. Game audio is WoW's own process tree (process loopback),
 * the microphone is the default capture device; both are converted to 48 kHz
 * and mixed in C. When the combat log closes a fight, its clip is cut from the
 * segments without re-encoding. recorder.h holds the logic and its numbers. */
#ifndef SF_RECORDER_WINDOWS_H
#define SF_RECORDER_WINDOWS_H
#include <initguid.h>
#include <d3d11_1.h>
#include <dxgi1_2.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mftransform.h>
#include <mferror.h>
#include <codecapi.h>
#include <strmif.h>
#include <evr.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audioclientactivationparams.h>
#include <roapi.h>
#include <winstring.h>
#include <windows.graphics.capture.h>
#include <windows.graphics.directx.direct3d11.h>
#include <dwmapi.h>
#include <knownfolders.h>
#include <shlobj.h>
#include <stdarg.h>
#include "recorder.h"

#define REC_RING 8
#define REC_RATE 48000
#define REC_AAC_FRAME 1024
#define REC_AUDIO_RING (REC_RATE * 8)
#define REC_AUDIO_LATENCY (REC_RATE / 10)
#define REC_TICKS 10000000LL

typedef __x_ABI_CWindows_CGraphics_CCapture_CIGraphicsCaptureItem WgcItem;
typedef __x_ABI_CWindows_CGraphics_CCapture_CIDirect3D11CaptureFramePool WgcPool;
typedef __x_ABI_CWindows_CGraphics_CCapture_CIDirect3D11CaptureFramePoolStatics2 WgcPoolStatics;
typedef __x_ABI_CWindows_CGraphics_CCapture_CIDirect3D11CaptureFrame WgcFrame;
typedef __x_ABI_CWindows_CGraphics_CCapture_CIGraphicsCaptureSession WgcSession;
typedef __x_ABI_CWindows_CGraphics_CCapture_CIGraphicsCaptureSession2 WgcSession2;
typedef __x_ABI_CWindows_CGraphics_CCapture_CIGraphicsCaptureSession3 WgcSession3;
typedef __x_ABI_CWindows_CGraphics_CCapture_CIGraphicsCaptureSessionStatics WgcSessionStatics;
typedef __x_ABI_CWindows_CGraphics_CDirectX_CDirect3D11_CIDirect3DDevice WgcDevice;
typedef __x_ABI_CWindows_CGraphics_CDirectX_CDirect3D11_CIDirect3DSurface WgcSurface;
typedef __x_ABI_CWindows_CFoundation_CIClosable WgcClosable;
typedef __x_ABI_CWindows_CGraphics_CSizeInt32 WgcSize;
static const IID rec_iid_item = {0x79c3f95b, 0x31f7, 0x4ec2, {0xa4, 0x64, 0x63, 0x2e, 0xf5, 0xd3, 0x07, 0x60}};
static const IID rec_iid_pool_statics = {0x589b103f, 0x6bbc, 0x5df5, {0xa9, 0x91, 0x02, 0xe2, 0x8b, 0x3b, 0x66, 0xd5}};
static const IID rec_iid_session2 = {0x2c39ae40, 0x7d2e, 0x5044, {0x80, 0x4e, 0x8b, 0x67, 0x99, 0xd4, 0xcf, 0x9e}};
static const IID rec_iid_session3 = {0xf2cdd966, 0x22ae, 0x5ea1, {0x95, 0x96, 0x3a, 0x28, 0x93, 0x44, 0xc3, 0xbe}};
static const IID rec_iid_session_statics = {0x2224a540, 0x5974, 0x49aa, {0xb2, 0x32, 0x08, 0x82, 0x53, 0x6f, 0x4c, 0xb5}};
static const IID rec_iid_device = {0xa37624ab, 0x8d5f, 0x4650, {0x9d, 0x3e, 0x9e, 0xae, 0x3d, 0x9b, 0xc6, 0x70}};
static const IID rec_iid_closable = {0x30d5a829, 0x7fa4, 0x4026, {0x83, 0xbb, 0xd7, 0x5b, 0xae, 0x4e, 0xa9, 0x9e}};
static const IID rec_iid_interop = {0x3628e81b, 0x3cac, 0x4c60, {0xb7, 0xf4, 0x23, 0xce, 0x0e, 0x0c, 0x33, 0x56}};
static const IID rec_iid_dxgi_access = {0xa9b3d012, 0x3df2, 0x4ee3, {0xb8, 0xd1, 0x86, 0x95, 0xf4, 0x57, 0xd3, 0xc1}};
typedef struct RecDxgiAccess RecDxgiAccess;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(RecDxgiAccess *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(RecDxgiAccess *);
    ULONG (STDMETHODCALLTYPE *Release)(RecDxgiAccess *);
    HRESULT (STDMETHODCALLTYPE *GetInterface)(RecDxgiAccess *, REFIID, void **);
} RecDxgiAccessVtbl;
struct RecDxgiAccess { const RecDxgiAccessVtbl *lpVtbl; };
STDAPI CreateDirect3D11DeviceFromDXGIDevice(IDXGIDevice *device, IInspectable **out);
/* IGraphicsCaptureItemInterop, whose SDK header declares no C calls. */
typedef struct RecInterop RecInterop;
typedef struct {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(RecInterop *, REFIID, void **);
    ULONG (STDMETHODCALLTYPE *AddRef)(RecInterop *);
    ULONG (STDMETHODCALLTYPE *Release)(RecInterop *);
    HRESULT (STDMETHODCALLTYPE *CreateForWindow)(RecInterop *, HWND, REFIID, void **);
    HRESULT (STDMETHODCALLTYPE *CreateForMonitor)(RecInterop *, HMONITOR, REFIID, void **);
} RecInteropVtbl;
struct RecInterop { const RecInteropVtbl *lpVtbl; };
static const CLSID rec_clsid_devices = {0xbcde0395, 0xe52f, 0x467c, {0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e}};
static const IID rec_iid_devices = {0xa95664d2, 0x9614, 0x4f35, {0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6}};
static const IID rec_iid_audio_client = {0x1cb9ad4c, 0xdbfa, 0x4c32, {0xb1, 0x78, 0xc2, 0xf5, 0x68, 0xa7, 0x03, 0xb2}};
static const IID rec_iid_audio_capture = {0xc8adbd64, 0xe71e, 0x48a0, {0xa4, 0xde, 0x18, 0x5c, 0x39, 0x5c, 0xd3, 0x17}};
static const IID rec_iid_activate_done = {0x41d949ab, 0x9862, 0x444a, {0x80, 0xf6, 0xc2, 0x61, 0x33, 0x4d, 0xa5, 0xeb}};
static const GUID rec_float_format = {0x00000003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};
static const IID rec_iid_codec_api = {0x901db4c7, 0x31ce, 0x41a2, {0x85, 0xdc, 0x8f, 0xa0, 0xbf, 0x41, 0xb8, 0xda}};

static const GUID rec_api_rate_control = {STATIC_CODECAPI_AVEncCommonRateControlMode};
static const GUID rec_api_quality_speed = {STATIC_CODECAPI_AVEncCommonQualityVsSpeed};
static const GUID rec_api_gop = {STATIC_CODECAPI_AVEncMPVGOPSize};
static const GUID rec_api_bframes = {STATIC_CODECAPI_AVEncMPVDefaultBPictureCount};
static const GUID rec_api_qp = {STATIC_CODECAPI_AVEncVideoEncodeQP};
static const GUID rec_api_frame_qp = {STATIC_CODECAPI_AVEncVideoEncodeFrameTypeQP};
static const GUID rec_api_low_latency = {STATIC_CODECAPI_AVLowLatencyMode};
static const GUID rec_api_mean_bitrate = {STATIC_CODECAPI_AVEncCommonMeanBitRate};

/* One file of the replay buffer: video from one keyframe to the next segment's. */
typedef struct RecSegment {
    char path[PATH_CAP]; int session, codec, w, h, closed;
    double start, end; LONGLONG start_pts, end_pts;
    struct RecSegment *next;
} RecSegment;
typedef struct { double from, to; RecFightResult fight; } RecClipJob;
typedef struct Recorder {
    char config[PATH_CAP], game[PATH_CAP], temp[PATH_CAP];
    CRITICAL_SECTION lock;
    RecorderSettings settings; volatile LONG settings_changed;
    HANDLE thread, stop;
    RecSegment *segments; int sessions;
    volatile LONG capturing;
    RecClipJob jobs[8]; int njobs;
    RecFight fight;
    /* Test hooks: a monitor instead of the game window, a fixed length. */
    HMONITOR test_monitor; double test_seconds; int test_device_audio; HWND test_window; DWORD test_pid;
} Recorder;

static void rec_log(Recorder *r, const char *format, ...) {
    char *path = malloc(PATH_CAP), *old = malloc(PATH_CAP);
    if (path && old && !addon_join(path, r->config, "recorder.log")) {
        uint64_t size = 0, stamp = 0;
        if (!sync_info(path, &size, &stamp) && size > 1024 * 1024) {
            snprintf(old, PATH_CAP, "%s.1", path); replace_file(path, old);
        }
        FILE *f = open_file(path, "ab");
        if (f) {
            SYSTEMTIME t; GetLocalTime(&t);
            fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
            va_list args; va_start(args, format); vfprintf(f, format, args); va_end(args);
            fputc('\n', f); fclose(f);
        }
    }
    free(path); free(old);
}
static double rec_epoch(void) {
    FILETIME ft; GetSystemTimePreciseAsFileTime(&ft);
    ULONGLONG v = ((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    return (double)(v - 116444736000000000ULL) / 1e7;
}
static LONGLONG rec_qpc(void) { LARGE_INTEGER v; QueryPerformanceCounter(&v); return v.QuadPart; }
static LONGLONG rec_qpf(void) { LARGE_INTEGER v; QueryPerformanceFrequency(&v); return v.QuadPart; }
/* Media Foundation reads a \\?\ path as a network share, so its URLs are plain. */
static wchar_t *rec_url(const char *path) {
    wchar_t *w = wide(path); if (!w) return NULL;
    for (wchar_t *c = w; *c; ++c) if (*c == '/') *c = '\\';
    return w;
}
#define REC_RELEASE(p) do { if (p) { IUnknown_Release((IUnknown *)(p)); (p) = NULL; } } while (0)

/* The recordings folder: the player's choice, or Videos\Simforever. */
static int rec_folder(const RecorderSettings *s, char *out) {
    if (s->folder[0]) { snprintf(out, PATH_CAP, "%s", s->folder); return 0; }
    PWSTR videos = NULL; int rc = -1;
    if (SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_Videos, KF_FLAG_CREATE, NULL, &videos))) {
        char utf[PATH_CAP];
        if (WideCharToMultiByte(CP_UTF8, 0, videos, -1, utf, PATH_CAP, NULL, NULL)) rc = addon_join(out, utf, "Simforever");
    }
    CoTaskMemFree(videos);
    return rc;
}

/* ---- finding the game: a visible top-level window whose process runs from
 * the detected Forever folder, the largest if there are several. ---- */
typedef struct { wchar_t game[PATH_CAP]; HWND best; DWORD pid; LONG area; } RecFind;
static void rec_normal(wchar_t *p) {
    for (wchar_t *q = p; *q; ++q) if (*q == '/') *q = '\\';
    size_t n = wcslen(p); while (n && p[n - 1] == '\\') p[--n] = 0;
}
static BOOL CALLBACK rec_find_window(HWND w, LPARAM lp) {
    RecFind *f = (RecFind *)lp;
    if (!IsWindowVisible(w) || GetWindow(w, GW_OWNER)) return TRUE;
    DWORD pid = 0; GetWindowThreadProcessId(w, &pid);
    if (!pid || pid == GetCurrentProcessId()) return TRUE;
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) return TRUE;
    wchar_t image[PATH_CAP]; DWORD n = PATH_CAP; BOOL ok = QueryFullProcessImageNameW(p, 0, image, &n); CloseHandle(p);
    if (!ok) return TRUE;
    rec_normal(image); wchar_t *slash = wcsrchr(image, '\\'); if (!slash) return TRUE; *slash = 0;
    if (_wcsicmp(image, f->game)) return TRUE;
    RECT c; GetClientRect(w, &c); LONG area = (c.right - c.left) * (c.bottom - c.top);
    if (!f->best || area > f->area || IsIconic(f->best)) { f->best = w; f->pid = pid; f->area = area; }
    return TRUE;
}
static HWND rec_game_window(const char *game, DWORD *pid) {
    RecFind *f = calloc(1, sizeof(*f)); HWND found = NULL;
    wchar_t *raw = calloc(PATH_CAP, sizeof(wchar_t));
    if (f && raw && MultiByteToWideChar(CP_UTF8, 0, game, -1, raw, PATH_CAP)) {
        rec_normal(raw);
        DWORD n = GetFullPathNameW(raw, PATH_CAP, f->game, NULL);
        if (!n || n >= PATH_CAP) wcscpy(f->game, raw);
        rec_normal(f->game);
        EnumWindows(rec_find_window, (LPARAM)f);
        found = f->best; if (pid) *pid = f->pid;
    }
    free(raw); free(f); return found;
}

/* ---- audio: a source fills a ring by its own clock, silence where nothing
 * arrived; the mixer reads behind real time. ---- */
typedef struct { IActivateAudioInterfaceCompletionHandler iface; HANDLE done; } RecActivate;
static HRESULT STDMETHODCALLTYPE rec_act_query(IActivateAudioInterfaceCompletionHandler *self, REFIID iid, void **out) {
    static const IID agile = {0x94ea2b94, 0xe9cc, 0x49e0, {0xc0, 0xff, 0xee, 0x64, 0xca, 0x8f, 0x5b, 0x90}};
    if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &rec_iid_activate_done) || IsEqualIID(iid, &agile)) { *out = self; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE rec_act_ref(IActivateAudioInterfaceCompletionHandler *self) { (void)self; return 1; }
static HRESULT STDMETHODCALLTYPE rec_act_done(IActivateAudioInterfaceCompletionHandler *self, IActivateAudioInterfaceAsyncOperation *op) {
    (void)op; SetEvent(((RecActivate *)self)->done); return S_OK;
}
static IActivateAudioInterfaceCompletionHandlerVtbl rec_act_vtbl = {rec_act_query, rec_act_ref, rec_act_ref, rec_act_done};

typedef struct {
    IAudioClient *client; IAudioCaptureClient *capture; HANDLE event;
    float *ring; LONGLONG next; int active, loopback, process; DWORD pid; ULONGLONG retry;
    const char *label;
} RecAudio;
static void rec_audio_close(RecAudio *a) {
    if (a->client) IAudioClient_Stop(a->client);
    REC_RELEASE(a->capture); REC_RELEASE(a->client);
    if (a->event) { CloseHandle(a->event); a->event = NULL; }
    a->active = 0; a->next = -1;
}
static void rec_audio_format(WAVEFORMATEXTENSIBLE *f) {
    memset(f, 0, sizeof(*f));
    f->Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE; f->Format.nChannels = 2; f->Format.nSamplesPerSec = REC_RATE;
    f->Format.wBitsPerSample = 32; f->Format.nBlockAlign = 8; f->Format.nAvgBytesPerSec = REC_RATE * 8;
    f->Format.cbSize = sizeof(*f) - sizeof(WAVEFORMATEX); f->Samples.wValidBitsPerSample = 32;
    f->dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT; f->SubFormat = rec_float_format;
}
/* WoW's own audio (its process tree), the default output in loopback when
 * that is unavailable, or the default microphone. */
static int rec_audio_open(Recorder *r, RecAudio *a) {
    HRESULT hr = E_FAIL; IMMDeviceEnumerator *devices = NULL; IMMDevice *device = NULL;
    DWORD flags = AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY | AUDCLNT_STREAMFLAGS_EVENTCALLBACK;
    WAVEFORMATEXTENSIBLE format; rec_audio_format(&format);
    a->next = -1; a->process = 0;
    if (a->loopback && a->pid) {
        AUDIOCLIENT_ACTIVATION_PARAMS params = {0};
        params.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
        params.ProcessLoopbackParams.TargetProcessId = a->pid;
        params.ProcessLoopbackParams.ProcessLoopbackMode = PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE;
        PROPVARIANT var; PropVariantInit(&var); var.vt = VT_BLOB; var.blob.cbSize = sizeof(params); var.blob.pBlobData = (BYTE *)&params;
        RecActivate handler = {{&rec_act_vtbl}, CreateEventW(NULL, FALSE, FALSE, NULL)};
        IActivateAudioInterfaceAsyncOperation *op = NULL;
        if (handler.done && SUCCEEDED(ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK, &rec_iid_audio_client, &var, &handler.iface, &op)) &&
            WaitForSingleObject(handler.done, 5000) == WAIT_OBJECT_0) {
            HRESULT result = E_FAIL; IUnknown *unknown = NULL;
            if (SUCCEEDED(IActivateAudioInterfaceAsyncOperation_GetActivateResult(op, &result, &unknown)) && SUCCEEDED(result) && unknown) {
                IUnknown_QueryInterface(unknown, &rec_iid_audio_client, (void **)&a->client);
                IUnknown_Release(unknown);
            }
        }
        REC_RELEASE(op); if (handler.done) CloseHandle(handler.done);
        if (a->client) {
            hr = IAudioClient_Initialize(a->client, AUDCLNT_SHAREMODE_SHARED, flags | AUDCLNT_STREAMFLAGS_LOOPBACK, 2000000, 0, &format.Format, NULL);
            if (FAILED(hr)) hr = IAudioClient_Initialize(a->client, AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK, 2000000, 0, &format.Format, NULL);
            if (SUCCEEDED(hr)) a->process = 1;
            else { rec_log(r, "game audio: process loopback refused the format (0x%08lx)", (unsigned long)hr); REC_RELEASE(a->client); }
        } else rec_log(r, "game audio: process loopback is unavailable on this Windows; using the default output");
    }
    if (!a->client) {
        if (FAILED(CoCreateInstance(&rec_clsid_devices, NULL, CLSCTX_ALL, &rec_iid_devices, (void **)&devices)) ||
            FAILED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(devices, a->loopback ? eRender : eCapture, eConsole, &device)) ||
            FAILED(IMMDevice_Activate(device, &rec_iid_audio_client, CLSCTX_ALL, NULL, (void **)&a->client))) goto fail;
        hr = IAudioClient_Initialize(a->client, AUDCLNT_SHAREMODE_SHARED, flags | (a->loopback ? AUDCLNT_STREAMFLAGS_LOOPBACK : 0), 2000000, 0, &format.Format, NULL);
        if (FAILED(hr)) goto fail;
    }
    a->event = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!a->event || FAILED(IAudioClient_SetEventHandle(a->client, a->event)) ||
        FAILED(IAudioClient_GetService(a->client, &rec_iid_audio_capture, (void **)&a->capture)) || FAILED(IAudioClient_Start(a->client))) goto fail;
    REC_RELEASE(device); REC_RELEASE(devices);
    a->active = 1;
    rec_log(r, "%s: %s", a->label, a->process ? "WoW process loopback" : a->loopback ? "default output loopback" : "default microphone");
    return 0;
fail:
    rec_log(r, "%s: not available (0x%08lx)", a->label, (unsigned long)hr);
    REC_RELEASE(device); REC_RELEASE(devices); rec_audio_close(a); a->retry = GetTickCount64() + 5000;
    return -1;
}
/* Copies waiting packets into the ring at the position their clock says. */
static void rec_audio_poll(Recorder *r, RecAudio *a, LONGLONG t0_100ns, LONGLONG now_100ns, LONGLONG mix_pos) {
    if (!a->active) { if (a->retry && GetTickCount64() >= a->retry) { a->retry = 0; rec_audio_open(r, a); } return; }
    for (;;) {
        UINT32 frames = 0; BYTE *data = NULL; DWORD flags = 0; UINT64 qpc = 0;
        HRESULT hr = IAudioCaptureClient_GetBuffer(a->capture, &data, &frames, &flags, NULL, &qpc);
        if (hr == AUDCLNT_S_BUFFER_EMPTY) return;
        if (FAILED(hr)) { rec_log(r, "%s: stopped (0x%08lx), reopening", a->label, (unsigned long)hr); rec_audio_close(a); a->retry = GetTickCount64() + 2000; return; }
        LONGLONG at = (qpc ? (LONGLONG)qpc : now_100ns) - t0_100ns;
        LONGLONG estimate = at * REC_RATE / REC_TICKS - (qpc ? 0 : (LONGLONG)frames);
        LONGLONG pos = a->next;
        if (pos < 0 || (flags & AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY) || pos - estimate > REC_RATE / 20 || estimate - pos > REC_RATE / 20) pos = estimate;
        a->next = pos + frames;
        if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT) && data) {
            const float *in = (const float *)data;
            for (UINT32 i = 0; i < frames; ++i) {
                LONGLONG p = pos + i;
                if (p < mix_pos || p >= mix_pos + REC_AUDIO_RING) continue;
                float *slot = a->ring + (size_t)(p % REC_AUDIO_RING) * 2;
                slot[0] = in[i * 2]; slot[1] = in[i * 2 + 1];
            }
        }
        IAudioCaptureClient_ReleaseBuffer(a->capture, frames);
    }
}

/* ---- the tracked NV12 frames: a texture is reused only once the encoder
 * has let go of the sample that wrapped it. ---- */
typedef struct { IMFAsyncCallback iface; volatile LONG *busy; } RecFrameDone;
static HRESULT STDMETHODCALLTYPE rec_done_query(IMFAsyncCallback *self, REFIID iid, void **out) {
    if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IMFAsyncCallback)) { *out = self; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE rec_done_ref(IMFAsyncCallback *self) { (void)self; return 1; }
static HRESULT STDMETHODCALLTYPE rec_done_params(IMFAsyncCallback *self, DWORD *flags, DWORD *queue) { (void)self; (void)flags; (void)queue; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE rec_done_invoke(IMFAsyncCallback *self, IMFAsyncResult *result) {
    IUnknown *sample = NULL;
    if (SUCCEEDED(IMFAsyncResult_GetObject(result, &sample)) && sample) IUnknown_Release(sample);
    InterlockedExchange(((RecFrameDone *)self)->busy, 0); return S_OK;
}
static IMFAsyncCallbackVtbl rec_done_vtbl = {rec_done_query, rec_done_ref, rec_done_ref, rec_done_params, rec_done_invoke};

typedef struct { IMFSinkWriter *w; RecSegment *seg; LONGLONG boundary; } RecWriter;
typedef struct {
    Recorder *r; HWND hwnd; DWORD pid; int id;
    LONGLONG qpf, t0_qpc, t0_100ns; double t0_epoch;
    ID3D11Device *dev; ID3D11DeviceContext *ctx; IMFDXGIDeviceManager *manager; UINT token; LUID luid;
    ID3D11VideoDevice *vdev; ID3D11VideoContext *vctx; ID3D11VideoProcessorEnumerator *venum; ID3D11VideoProcessor *vp;
    ID3D11Texture2D *crop; ID3D11VideoProcessorInputView *crop_view; int crop_w, crop_h, have_image;
    ID3D11Texture2D *nv12[REC_RING], *staging; ID3D11VideoProcessorOutputView *nv12_view[REC_RING];
    volatile LONG busy[REC_RING]; RecFrameDone done[REC_RING]; int next_slot;
    RecorderCrop geo; int out_w, out_h;
    /* Windows Graphics Capture, or Desktop Duplication as the fallback. */
    int source; WgcDevice *wdevice; WgcItem *item; WgcPool *pool; WgcSession *wsession; WgcSize pool_size;
    IDXGIOutputDuplication *dup; RECT output_rect;
    POINT client_offset; int client_w, client_h;
    IMFTransform *venc; IMFMediaEventGenerator *vevents; int async, provides, need, codec, hardware, software_input;
    IMFMediaType *vtype; int typed; LONGLONG frames_in, frames_dropped, frames_busy; IMFSample *pending[3]; int npending;
    RecAudio game, mic; LONGLONG mix_pos; IMFTransform *aac[3]; IMFMediaType *atype[3]; LONGLONG audio_end[3];
    RecWriter cur, closing; int restart, use_mic;
    char encoder[160];
} RecSession;

static void rec_segment_close(RecSession *s, RecWriter *w, LONGLONG end_pts) {
    if (!w->w) return;
    HRESULT hr = IMFSinkWriter_Finalize(w->w); REC_RELEASE(w->w);
    EnterCriticalSection(&s->r->lock);
    w->seg->end_pts = end_pts; w->seg->end = s->t0_epoch + (double)end_pts / REC_TICKS; w->seg->closed = SUCCEEDED(hr) ? 1 : -1;
    LeaveCriticalSection(&s->r->lock);
    w->seg = NULL;
}
static int rec_segment_open(RecSession *s, RecWriter *w, LONGLONG start_pts) {
    RecSegment *seg = calloc(1, sizeof(*seg)); IMFAttributes *attrs = NULL; wchar_t *path = NULL; HRESULT hr = E_FAIL;
    if (!seg) return -1;
    char name[96]; snprintf(name, sizeof(name), "s%d-%lld.mp4", s->id, start_pts / 10000);
    if (addon_join(seg->path, s->r->temp, name)) { free(seg); return -1; }
    path = rec_url(seg->path);
    if (!path || FAILED(MFCreateAttributes(&attrs, 3))) goto fail;
    IMFAttributes_SetGUID(attrs, &MF_TRANSCODE_CONTAINERTYPE, &MFTranscodeContainerType_MPEG4);
    IMFAttributes_SetUINT32(attrs, &MF_SINK_WRITER_DISABLE_THROTTLING, TRUE);
    IMFAttributes_SetUINT32(attrs, &MF_READWRITE_DISABLE_CONVERTERS, TRUE);
    hr = MFCreateSinkWriterFromURL(path, NULL, attrs, &w->w);
    DWORD index = 0;
    if (SUCCEEDED(hr)) hr = IMFSinkWriter_AddStream(w->w, s->vtype, &index);
    if (SUCCEEDED(hr)) hr = IMFSinkWriter_SetInputMediaType(w->w, index, s->vtype, NULL);
    for (int i = 0; i < 3 && SUCCEEDED(hr); ++i) {
        hr = IMFSinkWriter_AddStream(w->w, s->atype[i], &index);
        if (SUCCEEDED(hr)) hr = IMFSinkWriter_SetInputMediaType(w->w, index, s->atype[i], NULL);
    }
    if (SUCCEEDED(hr)) hr = IMFSinkWriter_BeginWriting(w->w);
    if (FAILED(hr)) goto fail;
    REC_RELEASE(attrs); free(path);
    seg->session = s->id; seg->codec = s->codec; seg->w = s->out_w; seg->h = s->out_h;
    seg->start_pts = start_pts; seg->start = s->t0_epoch + (double)start_pts / REC_TICKS; seg->end = seg->start;
    w->seg = seg;
    EnterCriticalSection(&s->r->lock);
    RecSegment **tail = &s->r->segments; while (*tail) tail = &(*tail)->next; *tail = seg;
    LeaveCriticalSection(&s->r->lock);
    return 0;
fail:
    rec_log(s->r, "could not start a buffer segment (0x%08lx)", (unsigned long)hr);
    REC_RELEASE(w->w); REC_RELEASE(attrs); free(path); free(seg); return -1;
}
/* Writes a compressed sample with its time made relative to the segment. */
static void rec_write(RecWriter *w, DWORD stream, IMFSample *sample, LONGLONG pts) {
    if (!w->w) return;
    IMFSample_SetSampleTime(sample, pts - w->seg->start_pts);
    IMFSample_DeleteItem(sample, &MFSampleExtension_DecodeTimestamp);
    IMFSinkWriter_WriteSample(w->w, stream, sample);
}

/* Annex B parameter sets from a keyframe, for a container that needs them. */
static void rec_sequence_header(RecSession *s, IMFSample *sample) {
    UINT32 size = 0;
    if (SUCCEEDED(IMFMediaType_GetBlobSize(s->vtype, &MF_MT_MPEG_SEQUENCE_HEADER, &size)) && size) return;
    IMFMediaBuffer *buffer = NULL; BYTE *data = NULL; DWORD length = 0;
    if (FAILED(IMFSample_ConvertToContiguousBuffer(sample, &buffer)) || FAILED(IMFMediaBuffer_Lock(buffer, &data, NULL, &length))) { REC_RELEASE(buffer); return; }
    BYTE *header = malloc(length); DWORD used = 0;
    for (DWORD i = 0; header && i + 4 < length;) {
        DWORD start = i, code = 0;
        if (data[i] == 0 && data[i + 1] == 0 && data[i + 2] == 1) code = 3;
        else if (data[i] == 0 && data[i + 1] == 0 && data[i + 2] == 0 && data[i + 3] == 1) code = 4;
        if (!code) { ++i; continue; }
        DWORD next = start + code;
        while (next + 3 < length && !(data[next] == 0 && data[next + 1] == 0 && (data[next + 2] == 1 || (data[next + 2] == 0 && data[next + 3] == 1)))) ++next;
        if (next + 3 >= length) next = length;
        BYTE nal = data[start + code];
        int type = s->codec == 1 ? (nal >> 1) & 0x3f : nal & 0x1f;
        int keep = s->codec == 1 ? type >= 32 && type <= 34 : type == 7 || type == 8;
        if (keep) { memcpy(header + used, data + start, next - start); used += next - start; }
        i = next;
    }
    if (used) IMFMediaType_SetBlob(s->vtype, &MF_MT_MPEG_SEQUENCE_HEADER, header, used);
    free(header); IMFMediaBuffer_Unlock(buffer); REC_RELEASE(buffer);
}
/* A compressed video sample: a keyframe REC_SEGMENT seconds into the current
 * segment starts the next one; the old one waits for audio up to it. */
static void rec_video_out(RecSession *s, IMFSample *sample) {
    LONGLONG pts = 0; IMFSample_GetSampleTime(sample, &pts);
    UINT32 key = 0; IMFSample_GetUINT32(sample, &MFSampleExtension_CleanPoint, &key);
    if (key && !s->cur.w && !s->typed) {
        IMFMediaType *current = NULL;
        if (SUCCEEDED(IMFTransform_GetOutputCurrentType(s->venc, 0, &current))) { REC_RELEASE(s->vtype); s->vtype = current; }
        rec_sequence_header(s, sample); s->typed = 1;
    }
    if (key && s->typed && (!s->cur.w || pts - s->cur.seg->start_pts >= (LONGLONG)(REC_SEGMENT * REC_TICKS))) {
        if (s->closing.w) rec_segment_close(s, &s->closing, s->closing.boundary);
        if (s->cur.w) { s->closing = s->cur; s->closing.boundary = pts; memset(&s->cur, 0, sizeof(s->cur)); }
        if (rec_segment_open(s, &s->cur, pts)) s->restart = 1;
    }
    if (s->cur.w && pts >= s->cur.seg->start_pts) rec_write(&s->cur, 0, sample, pts);
    else if (s->closing.w) rec_write(&s->closing, 0, sample, pts);
}
static void rec_audio_out(RecSession *s, int track, IMFSample *sample) {
    LONGLONG pts = 0, duration = 0; IMFSample_GetSampleTime(sample, &pts); IMFSample_GetSampleDuration(sample, &duration);
    s->audio_end[track] = pts + duration;
    if (s->closing.w && pts < s->closing.boundary) rec_write(&s->closing, 1 + track, sample, pts);
    else if (s->cur.w && pts >= s->cur.seg->start_pts) rec_write(&s->cur, 1 + track, sample, pts);
    if (s->closing.w && s->audio_end[0] >= s->closing.boundary && s->audio_end[1] >= s->closing.boundary && s->audio_end[2] >= s->closing.boundary)
        rec_segment_close(s, &s->closing, s->closing.boundary);
}

/* ---- encoders ---- */
static HRESULT rec_codec_set(ICodecAPI *api, const GUID *what, ULONGLONG value, VARTYPE type) {
    VARIANT v; memset(&v, 0, sizeof(v)); v.vt = type;
    if (type == VT_UI8) v.ullVal = value; else if (type == VT_BOOL) v.boolVal = value ? VARIANT_TRUE : VARIANT_FALSE; else v.ulVal = (ULONG)value;
    return ICodecAPI_SetValue(api, what, &v);
}
static long long rec_codec_get(ICodecAPI *api, const GUID *what) {
    VARIANT v; memset(&v, 0, sizeof(v));
    if (FAILED(ICodecAPI_GetValue(api, what, &v))) return -1;
    return v.vt == VT_UI8 ? (long long)v.ullVal : v.vt == VT_BOOL ? (v.boolVal != 0) : v.vt == VT_UI4 || v.vt == VT_I4 ? (long long)v.ulVal : -2;
}
/* The founder's OBS recording: constant QP 20, highest quality preset, two
 * B-frames, a keyframe every two seconds. Psycho-visual AQ has no Media
 * Foundation control; the driver applies its own default. */
static void rec_codec_settings(IMFTransform *t) {
    ICodecAPI *api = NULL;
    if (FAILED(IMFTransform_QueryInterface(t, &rec_iid_codec_api, (void **)&api))) return;
    rec_codec_set(api, &rec_api_rate_control, eAVEncCommonRateControlMode_Quality, VT_UI4);
    rec_codec_set(api, &rec_api_qp, 20, VT_UI8);
    rec_codec_set(api, &rec_api_frame_qp, 20ULL | (20ULL << 16) | (20ULL << 32), VT_UI8);
    rec_codec_set(api, &rec_api_quality_speed, 100, VT_UI4);
    rec_codec_set(api, &rec_api_gop, REC_FPS * 2, VT_UI4);
    HRESULT b = rec_codec_set(api, &rec_api_bframes, 2, VT_UI4); (void)b;
    rec_codec_set(api, &rec_api_low_latency, 0, VT_BOOL);
    ICodecAPI_Release(api);
}
static IMFMediaType *rec_video_type(RecSession *s, const GUID *subtype, int input) {
    IMFMediaType *t = NULL;
    if (FAILED(MFCreateMediaType(&t))) return NULL;
    IMFMediaType_SetGUID(t, &MF_MT_MAJOR_TYPE, &MFMediaType_Video);
    IMFMediaType_SetGUID(t, &MF_MT_SUBTYPE, subtype);
    IMFMediaType_SetUINT64(t, &MF_MT_FRAME_SIZE, ((UINT64)s->out_w << 32) | (UINT32)s->out_h);
    IMFMediaType_SetUINT64(t, &MF_MT_FRAME_RATE, ((UINT64)REC_FPS << 32) | 1);
    IMFMediaType_SetUINT64(t, &MF_MT_PIXEL_ASPECT_RATIO, ((UINT64)1 << 32) | 1);
    IMFMediaType_SetUINT32(t, &MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
    IMFMediaType_SetUINT32(t, &MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709);
    IMFMediaType_SetUINT32(t, &MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709);
    IMFMediaType_SetUINT32(t, &MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709);
    IMFMediaType_SetUINT32(t, &MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
    if (input) IMFMediaType_SetUINT32(t, &MF_MT_DEFAULT_STRIDE, (UINT32)s->out_w);
    else {
        IMFMediaType_SetUINT32(t, &MF_MT_AVG_BITRATE, 80000000);
        IMFMediaType_SetUINT32(t, &MF_MT_MPEG2_PROFILE, s->codec == 1 ? eAVEncH265VProfile_Main_420_8 : eAVEncH264VProfile_High);
    }
    return t;
}
static int rec_encoder_try(RecSession *s, IMFActivate *activate, int codec, int hardware) {
    IMFTransform *t = NULL; IMFAttributes *attrs = NULL; HRESULT hr;
    s->codec = codec;
    if (FAILED(IMFActivate_ActivateObject(activate, &IID_IMFTransform, (void **)&t))) return -1;
    UINT32 async = 0;
    if (SUCCEEDED(IMFTransform_GetAttributes(t, &attrs)) && attrs) {
        IMFAttributes_GetUINT32(attrs, &MF_TRANSFORM_ASYNC, &async);
        if (async) IMFAttributes_SetUINT32(attrs, &MF_TRANSFORM_ASYNC_UNLOCK, TRUE);
        REC_RELEASE(attrs);
    }
    s->software_input = 0;
    hr = IMFTransform_ProcessMessage(t, MFT_MESSAGE_SET_D3D_MANAGER, (ULONG_PTR)s->manager);
    if (FAILED(hr)) { if (hardware) goto fail; s->software_input = 1; }
    rec_codec_settings(t);
    IMFMediaType *out = rec_video_type(s, codec == 1 ? &MFVideoFormat_HEVC : &MFVideoFormat_H264, 0), *in = rec_video_type(s, &MFVideoFormat_NV12, 1);
    hr = out && in ? IMFTransform_SetOutputType(t, 0, out, 0) : E_OUTOFMEMORY;
    if (SUCCEEDED(hr)) hr = IMFTransform_SetInputType(t, 0, in, 0);
    REC_RELEASE(in);
    if (FAILED(hr)) { REC_RELEASE(out); goto fail; }
    rec_codec_settings(t);
    ICodecAPI *api = NULL;
    if (SUCCEEDED(IMFTransform_QueryInterface(t, &rec_iid_codec_api, (void **)&api))) {
        rec_log(s->r, "encoder settings now: rate control %lld, QP %lld, frame QP 0x%llx, quality/speed %lld, GOP %lld, B-frames %lld, low latency %lld",
                rec_codec_get(api, &rec_api_rate_control), rec_codec_get(api, &rec_api_qp), rec_codec_get(api, &rec_api_frame_qp), rec_codec_get(api, &rec_api_quality_speed),
                rec_codec_get(api, &rec_api_gop), rec_codec_get(api, &rec_api_bframes), rec_codec_get(api, &rec_api_low_latency));
        ICodecAPI_Release(api);
    }
    MFT_OUTPUT_STREAM_INFO info = {0}; IMFTransform_GetOutputStreamInfo(t, 0, &info);
    s->provides = (info.dwFlags & (MFT_OUTPUT_STREAM_PROVIDES_SAMPLES | MFT_OUTPUT_STREAM_CAN_PROVIDE_SAMPLES)) != 0;
    s->async = async != 0; s->hardware = hardware; s->venc = t; s->vtype = out;
    if (s->async && FAILED(IMFTransform_QueryInterface(t, &IID_IMFMediaEventGenerator, (void **)&s->vevents))) goto fail_typed;
    IMFTransform_ProcessMessage(t, MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0);
    IMFTransform_ProcessMessage(t, MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0);
    WCHAR *name = NULL; UINT32 n = 0;
    if (SUCCEEDED(IMFActivate_GetAllocatedString(activate, &MFT_FRIENDLY_NAME_Attribute, &name, &n))) {
        WideCharToMultiByte(CP_UTF8, 0, name, -1, s->encoder, sizeof(s->encoder), NULL, NULL); CoTaskMemFree(name);
    }
    return 0;
fail_typed:
    s->venc = NULL; REC_RELEASE(s->vtype);
fail:
    REC_RELEASE(t); IMFActivate_ShutdownObject(activate); return -1;
}
/* HEVC on the capture adapter's hardware encoder, then H.264 there, then
 * Microsoft's software H.264. */
static int rec_encoder_open(RecSession *s) {
    struct { const GUID *subtype; int codec; UINT32 flags; } order[] = {
        {&MFVideoFormat_HEVC, 1, MFT_ENUM_FLAG_HARDWARE | MFT_ENUM_FLAG_SORTANDFILTER},
        {&MFVideoFormat_H264, 2, MFT_ENUM_FLAG_HARDWARE | MFT_ENUM_FLAG_SORTANDFILTER},
        {&MFVideoFormat_H264, 2, MFT_ENUM_FLAG_SYNCMFT | MFT_ENUM_FLAG_LOCALMFT | MFT_ENUM_FLAG_SORTANDFILTER},
    };
    for (size_t k = 0; k < sizeof(order) / sizeof(*order); ++k) {
        MFT_REGISTER_TYPE_INFO in = {MFMediaType_Video, MFVideoFormat_NV12}, out = {MFMediaType_Video, *order[k].subtype};
        IMFActivate **list = NULL; UINT32 count = 0; IMFAttributes *filter = NULL;
        int hardware = (order[k].flags & MFT_ENUM_FLAG_HARDWARE) != 0;
        if (hardware && SUCCEEDED(MFCreateAttributes(&filter, 1))) IMFAttributes_SetBlob(filter, &MFT_ENUM_ADAPTER_LUID, (UINT8 *)&s->luid, sizeof(s->luid));
        HRESULT hr = hardware ? MFTEnum2(MFT_CATEGORY_VIDEO_ENCODER, order[k].flags, &in, &out, filter, &list, &count)
                              : MFTEnumEx(MFT_CATEGORY_VIDEO_ENCODER, order[k].flags, &in, &out, &list, &count);
        REC_RELEASE(filter);
        int ok = 0;
        for (UINT32 i = 0; SUCCEEDED(hr) && i < count; ++i) {
            if (!ok && !rec_encoder_try(s, list[i], order[k].codec, hardware)) ok = 1;
            IMFActivate_Release(list[i]);
        }
        CoTaskMemFree(list);
        if (ok) {
            rec_log(s->r, "video encoder: %s %s (%s), %dx%d at %d fps", order[k].codec == 1 ? "HEVC" : "H.264",
                    hardware ? "hardware" : "software", s->encoder[0] ? s->encoder : "unnamed", s->out_w, s->out_h, REC_FPS);
            return 0;
        }
        rec_log(s->r, "video encoder: no usable %s %s encoder", order[k].codec == 1 ? "HEVC" : "H.264", hardware ? "hardware" : "software");
    }
    return -1;
}
static void rec_video_drain_outputs(RecSession *s, int wait_drain);
static void rec_video_submit(RecSession *s, IMFSample *sample) {
    if (SUCCEEDED(IMFTransform_ProcessInput(s->venc, 0, sample, 0))) { ++s->frames_in; if (s->async) --s->need; } else ++s->frames_dropped;
}
/* Hands the encoder what it asked for and takes what it finished. A frame
 * that arrives before the encoder asks waits in a short queue. */
static void rec_video_events(RecSession *s) {
    if (!s->async) return;
    for (;;) {
        while (s->need > 0 && s->npending) {
            IMFSample *next = s->pending[0]; memmove(s->pending, s->pending + 1, sizeof(*s->pending) * (size_t)--s->npending);
            rec_video_submit(s, next); IMFSample_Release(next);
        }
        IMFMediaEvent *event = NULL;
        if (FAILED(IMFMediaEventGenerator_GetEvent(s->vevents, MF_EVENT_FLAG_NO_WAIT, &event)) || !event) return;
        MediaEventType type = MEUnknown; IMFMediaEvent_GetType(event, &type); IMFMediaEvent_Release(event);
        if (type == METransformNeedInput) ++s->need;
        else if (type == METransformHaveOutput) rec_video_drain_outputs(s, 0);
    }
}
static void rec_video_drain_outputs(RecSession *s, int wait_drain) {
    (void)wait_drain;
    for (;;) {
        MFT_OUTPUT_DATA_BUFFER out = {0}; DWORD status = 0; IMFSample *mine = NULL;
        if (!s->provides) {
            MFT_OUTPUT_STREAM_INFO info = {0}; IMFTransform_GetOutputStreamInfo(s->venc, 0, &info);
            IMFMediaBuffer *buffer = NULL;
            if (FAILED(MFCreateSample(&mine)) || FAILED(MFCreateMemoryBuffer(info.cbSize ? info.cbSize : (DWORD)(s->out_w * s->out_h * 2), &buffer))) { REC_RELEASE(mine); return; }
            IMFSample_AddBuffer(mine, buffer); IMFMediaBuffer_Release(buffer); out.pSample = mine;
        }
        HRESULT hr = IMFTransform_ProcessOutput(s->venc, 0, 1, &out, &status);
        if (out.pEvents) IMFCollection_Release(out.pEvents);
        if (hr == MF_E_TRANSFORM_STREAM_CHANGE) {
            IMFMediaType *type = NULL;
            if (SUCCEEDED(IMFTransform_GetOutputAvailableType(s->venc, 0, 0, &type))) { IMFTransform_SetOutputType(s->venc, 0, type, 0); IMFMediaType_Release(type); }
            REC_RELEASE(mine); if (out.pSample && out.pSample != mine) IMFSample_Release(out.pSample);
            continue;
        }
        if (FAILED(hr)) { REC_RELEASE(mine); return; }
        if (out.pSample) { rec_video_out(s, out.pSample); if (out.pSample != mine) IMFSample_Release(out.pSample); }
        REC_RELEASE(mine);
        if (s->async) return;
    }
}
static void rec_video_feed(RecSession *s, IMFSample *sample) {
    if (!s->async) { rec_video_submit(s, sample); rec_video_drain_outputs(s, 0); return; }
    rec_video_events(s);
    if (s->need > 0 && !s->npending) rec_video_submit(s, sample);
    else if (s->npending < (int)(sizeof(s->pending) / sizeof(*s->pending))) { IMFSample_AddRef(sample); s->pending[s->npending++] = sample; }
    else ++s->frames_dropped;
    rec_video_events(s);
}
static int rec_audio_encoders(RecSession *s) {
    for (int i = 0; i < 3; ++i) {
        MFT_REGISTER_TYPE_INFO in = {MFMediaType_Audio, MFAudioFormat_PCM}, out = {MFMediaType_Audio, MFAudioFormat_AAC};
        IMFActivate **list = NULL; UINT32 count = 0;
        if (FAILED(MFTEnumEx(MFT_CATEGORY_AUDIO_ENCODER, MFT_ENUM_FLAG_SYNCMFT | MFT_ENUM_FLAG_LOCALMFT | MFT_ENUM_FLAG_SORTANDFILTER, &in, &out, &list, &count)) || !count) return -1;
        HRESULT hr = IMFActivate_ActivateObject(list[0], &IID_IMFTransform, (void **)&s->aac[i]);
        for (UINT32 k = 0; k < count; ++k) IMFActivate_Release(list[k]);
        CoTaskMemFree(list);
        if (FAILED(hr)) return -1;
        IMFMediaType *o = NULL, *p = NULL; MFCreateMediaType(&o); MFCreateMediaType(&p);
        if (!o || !p) { REC_RELEASE(o); REC_RELEASE(p); return -1; }
        IMFMediaType_SetGUID(o, &MF_MT_MAJOR_TYPE, &MFMediaType_Audio); IMFMediaType_SetGUID(o, &MF_MT_SUBTYPE, &MFAudioFormat_AAC);
        IMFMediaType_SetUINT32(o, &MF_MT_AUDIO_BITS_PER_SAMPLE, 16); IMFMediaType_SetUINT32(o, &MF_MT_AUDIO_SAMPLES_PER_SECOND, REC_RATE);
        IMFMediaType_SetUINT32(o, &MF_MT_AUDIO_NUM_CHANNELS, 2);
        /* 192 kbps is the Windows AAC encoder's maximum; OBS used 320/320/256. */
        IMFMediaType_SetUINT32(o, &MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 24000);
        IMFMediaType_SetUINT32(o, &MF_MT_AAC_PAYLOAD_TYPE, 0); IMFMediaType_SetUINT32(o, &MF_MT_AAC_AUDIO_PROFILE_LEVEL_INDICATION, 0x29);
        IMFMediaType_SetGUID(p, &MF_MT_MAJOR_TYPE, &MFMediaType_Audio); IMFMediaType_SetGUID(p, &MF_MT_SUBTYPE, &MFAudioFormat_PCM);
        IMFMediaType_SetUINT32(p, &MF_MT_AUDIO_BITS_PER_SAMPLE, 16); IMFMediaType_SetUINT32(p, &MF_MT_AUDIO_SAMPLES_PER_SECOND, REC_RATE);
        IMFMediaType_SetUINT32(p, &MF_MT_AUDIO_NUM_CHANNELS, 2); IMFMediaType_SetUINT32(p, &MF_MT_AUDIO_BLOCK_ALIGNMENT, 4);
        IMFMediaType_SetUINT32(p, &MF_MT_AUDIO_AVG_BYTES_PER_SECOND, REC_RATE * 4);
        hr = IMFTransform_SetOutputType(s->aac[i], 0, o, 0);
        if (SUCCEEDED(hr)) hr = IMFTransform_SetInputType(s->aac[i], 0, p, 0);
        IMFMediaType_Release(o); IMFMediaType_Release(p);
        if (FAILED(hr) || FAILED(IMFTransform_GetOutputCurrentType(s->aac[i], 0, &s->atype[i]))) return -1;
        IMFTransform_ProcessMessage(s->aac[i], MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0);
    }
    rec_log(s->r, "audio: AAC 48 kHz stereo at 192 kbps on three tracks (mix, game, microphone)");
    return 0;
}
static void rec_audio_encode(RecSession *s, int track, const short *pcm, LONGLONG pos) {
    IMFSample *sample = NULL; IMFMediaBuffer *buffer = NULL; BYTE *data = NULL;
    if (FAILED(MFCreateSample(&sample)) || FAILED(MFCreateMemoryBuffer(REC_AAC_FRAME * 4, &buffer)) || FAILED(IMFMediaBuffer_Lock(buffer, &data, NULL, NULL))) { REC_RELEASE(buffer); REC_RELEASE(sample); return; }
    memcpy(data, pcm, REC_AAC_FRAME * 4); IMFMediaBuffer_Unlock(buffer); IMFMediaBuffer_SetCurrentLength(buffer, REC_AAC_FRAME * 4);
    IMFSample_AddBuffer(sample, buffer); IMFMediaBuffer_Release(buffer);
    IMFSample_SetSampleTime(sample, pos * REC_TICKS / REC_RATE); IMFSample_SetSampleDuration(sample, (LONGLONG)REC_AAC_FRAME * REC_TICKS / REC_RATE);
    IMFTransform_ProcessInput(s->aac[track], 0, sample, 0); IMFSample_Release(sample);
    for (;;) {
        MFT_OUTPUT_STREAM_INFO info = {0}; IMFTransform_GetOutputStreamInfo(s->aac[track], 0, &info);
        IMFSample *out = NULL; IMFMediaBuffer *ob = NULL;
        if (FAILED(MFCreateSample(&out)) || FAILED(MFCreateMemoryBuffer(info.cbSize ? info.cbSize : 8192, &ob))) { REC_RELEASE(out); return; }
        IMFSample_AddBuffer(out, ob); IMFMediaBuffer_Release(ob);
        MFT_OUTPUT_DATA_BUFFER o = {0}; o.pSample = out; DWORD status = 0;
        HRESULT hr = IMFTransform_ProcessOutput(s->aac[track], 0, 1, &o, &status);
        if (o.pEvents) IMFCollection_Release(o.pEvents);
        if (SUCCEEDED(hr)) rec_audio_out(s, track, out);
        IMFSample_Release(out);
        if (FAILED(hr)) return;
    }
}
/* Mixes and encodes every whole AAC frame that is far enough behind now. */
static void rec_audio_mix(RecSession *s, LONGLONG now_100ns) {
    LONGLONG target = (now_100ns - s->t0_100ns) * REC_RATE / REC_TICKS - REC_AUDIO_LATENCY;
    static short pcm[3][REC_AAC_FRAME * 2];
    int mic = s->use_mic && s->mic.active;
    while (s->mix_pos + REC_AAC_FRAME <= target) {
        for (int i = 0; i < REC_AAC_FRAME; ++i) {
            size_t at = (size_t)((s->mix_pos + i) % REC_AUDIO_RING) * 2;
            for (int c = 0; c < 2; ++c) {
                float g = s->game.ring[at + c], m = mic ? s->mic.ring[at + c] : 0.0f, x = g + m;
                s->game.ring[at + c] = 0; s->mic.ring[at + c] = 0;
                if (x > 1) x = 1; if (x < -1) x = -1; if (g > 1) g = 1; if (g < -1) g = -1; if (m > 1) m = 1; if (m < -1) m = -1;
                pcm[0][i * 2 + c] = (short)(x * 32767); pcm[1][i * 2 + c] = (short)(g * 32767); pcm[2][i * 2 + c] = (short)(m * 32767);
            }
        }
        for (int t = 0; t < 3; ++t) rec_audio_encode(s, t, pcm[t], s->mix_pos);
        s->mix_pos += REC_AAC_FRAME;
    }
}

/* ---- capture sources ---- */
static int rec_view_create(RecSession *s) {
    REC_RELEASE(s->crop_view); REC_RELEASE(s->crop);
    D3D11_TEXTURE2D_DESC d = {0};
    d.Width = (UINT)s->geo.w; d.Height = (UINT)s->geo.h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    d.SampleDesc.Count = 1; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(ID3D11Device_CreateTexture2D(s->dev, &d, NULL, &s->crop))) return -1;
    REC_RELEASE(s->vp); REC_RELEASE(s->venum);
    D3D11_VIDEO_PROCESSOR_CONTENT_DESC c = {0};
    c.InputFrameFormat = D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE; c.InputWidth = d.Width; c.InputHeight = d.Height;
    c.OutputWidth = (UINT)s->out_w; c.OutputHeight = (UINT)s->out_h; c.InputFrameRate.Numerator = REC_FPS; c.InputFrameRate.Denominator = 1;
    c.OutputFrameRate = c.InputFrameRate; c.Usage = D3D11_VIDEO_USAGE_PLAYBACK_NORMAL;
    if (FAILED(ID3D11VideoDevice_CreateVideoProcessorEnumerator(s->vdev, &c, &s->venum)) ||
        FAILED(ID3D11VideoDevice_CreateVideoProcessor(s->vdev, s->venum, 0, &s->vp))) return -1;
    D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC iv = {0}; iv.ViewDimension = D3D11_VPIV_DIMENSION_TEXTURE2D;
    if (FAILED(ID3D11VideoDevice_CreateVideoProcessorInputView(s->vdev, (ID3D11Resource *)s->crop, s->venum, &iv, &s->crop_view))) return -1;
    for (int i = 0; i < REC_RING; ++i) {
        REC_RELEASE(s->nv12_view[i]);
        D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC ov = {0}; ov.ViewDimension = D3D11_VPOV_DIMENSION_TEXTURE2D;
        if (FAILED(ID3D11VideoDevice_CreateVideoProcessorOutputView(s->vdev, (ID3D11Resource *)s->nv12[i], s->venum, &ov, &s->nv12_view[i]))) return -1;
    }
    ID3D11VideoContext1 *v1 = NULL;
    if (SUCCEEDED(ID3D11VideoContext_QueryInterface(s->vctx, &IID_ID3D11VideoContext1, (void **)&v1))) {
        ID3D11VideoContext1_VideoProcessorSetStreamColorSpace1(v1, s->vp, 0, DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709);
        ID3D11VideoContext1_VideoProcessorSetOutputColorSpace1(v1, s->vp, DXGI_COLOR_SPACE_YCBCR_STUDIO_G22_LEFT_P709);
        ID3D11VideoContext1_Release(v1);
    } else {
        D3D11_VIDEO_PROCESSOR_COLOR_SPACE in = {0}, out = {0};
        in.RGB_Range = 0; out.YCbCr_Matrix = 1; out.Nominal_Range = D3D11_VIDEO_PROCESSOR_NOMINAL_RANGE_16_235;
        ID3D11VideoContext_VideoProcessorSetStreamColorSpace(s->vctx, s->vp, 0, &in);
        ID3D11VideoContext_VideoProcessorSetOutputColorSpace(s->vctx, s->vp, &out);
    }
    ID3D11VideoContext_VideoProcessorSetStreamFrameFormat(s->vctx, s->vp, 0, D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE);
    ID3D11VideoContext_VideoProcessorSetStreamAutoProcessingMode(s->vctx, s->vp, 0, FALSE);
    s->crop_w = s->geo.w; s->crop_h = s->geo.h; s->have_image = 0;
    const float black[4] = {0, 0, 0, 1}; ID3D11RenderTargetView *rt = NULL;
    if (SUCCEEDED(ID3D11Device_CreateRenderTargetView(s->dev, (ID3D11Resource *)s->crop, NULL, &rt))) { ID3D11DeviceContext_ClearRenderTargetView(s->ctx, rt, black); ID3D11RenderTargetView_Release(rt); }
    return 0;
}
/* Where the client area sits inside a window capture, in physical pixels. */
static int rec_client_box(RecSession *s) {
    RECT client, frame; POINT origin = {0, 0};
    if (s->r->test_monitor) {
        MONITORINFO mi = {sizeof(mi)}; if (!GetMonitorInfoW(s->r->test_monitor, &mi)) return -1;
        s->client_offset.x = s->client_offset.y = 0; s->client_w = mi.rcMonitor.right - mi.rcMonitor.left; s->client_h = mi.rcMonitor.bottom - mi.rcMonitor.top;
        return 0;
    }
    if (!IsWindow(s->hwnd) || IsIconic(s->hwnd) || !GetClientRect(s->hwnd, &client) || !ClientToScreen(s->hwnd, &origin)) return -1;
    if (FAILED(DwmGetWindowAttribute(s->hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &frame, sizeof(frame)))) GetWindowRect(s->hwnd, &frame);
    s->client_w = client.right - client.left; s->client_h = client.bottom - client.top;
    if (s->source == 2) { s->client_offset.x = origin.x - s->output_rect.left; s->client_offset.y = origin.y - s->output_rect.top; }
    else { s->client_offset.x = origin.x - frame.left; s->client_offset.y = origin.y - frame.top; }
    return s->client_w > 0 && s->client_h > 0 ? 0 : -1;
}
static void rec_wgc_close(RecSession *s) {
    WgcClosable *c = NULL;
    if (s->wsession && SUCCEEDED(IUnknown_QueryInterface((IUnknown *)s->wsession, &rec_iid_closable, (void **)&c))) { __x_ABI_CWindows_CFoundation_CIClosable_Close(c); REC_RELEASE(c); }
    if (s->pool && SUCCEEDED(IUnknown_QueryInterface((IUnknown *)s->pool, &rec_iid_closable, (void **)&c))) { __x_ABI_CWindows_CFoundation_CIClosable_Close(c); REC_RELEASE(c); }
    REC_RELEASE(s->wsession); REC_RELEASE(s->pool); REC_RELEASE(s->item); REC_RELEASE(s->wdevice);
}
static IInspectable *rec_factory(const wchar_t *name, const IID *iid) {
    HSTRING_HEADER header; HSTRING string = NULL; IInspectable *factory = NULL;
    if (SUCCEEDED(WindowsCreateStringReference(name, (UINT32)wcslen(name), &header, &string))) RoGetActivationFactory(string, iid, (void **)&factory);
    return factory;
}
static int rec_wgc_open(RecSession *s) {
    WgcSessionStatics *statics = (WgcSessionStatics *)rec_factory(L"Windows.Graphics.Capture.GraphicsCaptureSession", &rec_iid_session_statics);
    boolean supported = 0;
    if (statics) { __x_ABI_CWindows_CGraphics_CCapture_CIGraphicsCaptureSessionStatics_IsSupported(statics, &supported); REC_RELEASE(statics); }
    if (!supported) return -1;
    RecInterop *interop = (RecInterop *)rec_factory(L"Windows.Graphics.Capture.GraphicsCaptureItem", &rec_iid_interop);
    IDXGIDevice *dxgi = NULL; IInspectable *inspectable = NULL; HRESULT hr = E_FAIL;
    if (interop) {
        hr = s->r->test_monitor ? interop->lpVtbl->CreateForMonitor(interop, s->r->test_monitor, &rec_iid_item, (void **)&s->item)
                                : interop->lpVtbl->CreateForWindow(interop, s->hwnd, &rec_iid_item, (void **)&s->item);
        REC_RELEASE(interop);
    }
    if (SUCCEEDED(hr)) hr = ID3D11Device_QueryInterface(s->dev, &IID_IDXGIDevice, (void **)&dxgi);
    if (SUCCEEDED(hr)) hr = CreateDirect3D11DeviceFromDXGIDevice(dxgi, &inspectable);
    if (SUCCEEDED(hr)) hr = IInspectable_QueryInterface(inspectable, &rec_iid_device, (void **)&s->wdevice);
    REC_RELEASE(inspectable); REC_RELEASE(dxgi);
    WgcPoolStatics *pools = SUCCEEDED(hr) ? (WgcPoolStatics *)rec_factory(L"Windows.Graphics.Capture.Direct3D11CaptureFramePool", &rec_iid_pool_statics) : NULL;
    if (SUCCEEDED(hr)) hr = __x_ABI_CWindows_CGraphics_CCapture_CIGraphicsCaptureItem_get_Size(s->item, &s->pool_size);
    if (SUCCEEDED(hr) && pools) hr = __x_ABI_CWindows_CGraphics_CCapture_CIDirect3D11CaptureFramePoolStatics2_CreateFreeThreaded(pools, s->wdevice,
            DirectXPixelFormat_B8G8R8A8UIntNormalized, 2, s->pool_size, &s->pool);
    else if (SUCCEEDED(hr)) hr = E_FAIL;
    REC_RELEASE(pools);
    if (SUCCEEDED(hr)) hr = __x_ABI_CWindows_CGraphics_CCapture_CIDirect3D11CaptureFramePool_CreateCaptureSession(s->pool, s->item, &s->wsession);
    if (FAILED(hr)) { rec_log(s->r, "window capture unavailable (0x%08lx)", (unsigned long)hr); rec_wgc_close(s); return -1; }
    WgcSession2 *s2 = NULL; WgcSession3 *s3 = NULL;
    if (SUCCEEDED(IUnknown_QueryInterface((IUnknown *)s->wsession, &rec_iid_session2, (void **)&s2))) { __x_ABI_CWindows_CGraphics_CCapture_CIGraphicsCaptureSession2_put_IsCursorCaptureEnabled(s2, 0); REC_RELEASE(s2); }
    if (SUCCEEDED(IUnknown_QueryInterface((IUnknown *)s->wsession, &rec_iid_session3, (void **)&s3))) { __x_ABI_CWindows_CGraphics_CCapture_CIGraphicsCaptureSession3_put_IsBorderRequired(s3, 0); REC_RELEASE(s3); }
    hr = __x_ABI_CWindows_CGraphics_CCapture_CIGraphicsCaptureSession_StartCapture(s->wsession);
    if (FAILED(hr)) { rec_log(s->r, "window capture did not start (0x%08lx)", (unsigned long)hr); rec_wgc_close(s); return -1; }
    s->source = 1; return 0;
}
/* Copies the newest window frame's crop into the crop texture. */
static void rec_wgc_frame(RecSession *s) {
    WgcFrame *frame = NULL, *newest = NULL;
    while (SUCCEEDED(__x_ABI_CWindows_CGraphics_CCapture_CIDirect3D11CaptureFramePool_TryGetNextFrame(s->pool, &frame)) && frame) { REC_RELEASE(newest); newest = frame; frame = NULL; }
    if (!newest) return;
    WgcSize size = {0}; WgcSurface *surface = NULL; RecDxgiAccess *access = NULL; ID3D11Texture2D *texture = NULL;
    __x_ABI_CWindows_CGraphics_CCapture_CIDirect3D11CaptureFrame_get_ContentSize(newest, &size);
    if (SUCCEEDED(__x_ABI_CWindows_CGraphics_CCapture_CIDirect3D11CaptureFrame_get_Surface(newest, &surface)) &&
        SUCCEEDED(IUnknown_QueryInterface((IUnknown *)surface, &rec_iid_dxgi_access, (void **)&access)) &&
        SUCCEEDED(access->lpVtbl->GetInterface(access, &IID_ID3D11Texture2D, (void **)&texture))) {
        D3D11_TEXTURE2D_DESC d; ID3D11Texture2D_GetDesc(texture, &d);
        LONG x = s->client_offset.x + s->geo.x, y = s->client_offset.y + s->geo.y;
        if (x >= 0 && y >= 0 && x + s->geo.w <= (LONG)d.Width && y + s->geo.h <= (LONG)d.Height && x + s->geo.w <= size.Width && y + s->geo.h <= size.Height) {
            D3D11_BOX box = {(UINT)x, (UINT)y, 0, (UINT)(x + s->geo.w), (UINT)(y + s->geo.h), 1};
            ID3D11DeviceContext_CopySubresourceRegion(s->ctx, (ID3D11Resource *)s->crop, 0, 0, 0, 0, (ID3D11Resource *)texture, 0, &box);
            s->have_image = 1;
        }
    }
    REC_RELEASE(texture); REC_RELEASE(access); REC_RELEASE(surface);
    if (size.Width != s->pool_size.Width || size.Height != s->pool_size.Height) {
        s->pool_size = size;
        __x_ABI_CWindows_CGraphics_CCapture_CIDirect3D11CaptureFramePool_Recreate(s->pool, s->wdevice,
            DirectXPixelFormat_B8G8R8A8UIntNormalized, 2, size);
    }
    REC_RELEASE(newest);
}
static int rec_dup_open(RecSession *s, IDXGIAdapter1 *adapter, HMONITOR monitor) {
    IDXGIOutput *output = NULL; IDXGIOutput1 *output1 = NULL; HRESULT hr = E_FAIL;
    for (UINT i = 0; IDXGIAdapter1_EnumOutputs(adapter, i, &output) != DXGI_ERROR_NOT_FOUND; ++i) {
        DXGI_OUTPUT_DESC d; IDXGIOutput_GetDesc(output, &d);
        if (d.Monitor == monitor) { s->output_rect = d.DesktopCoordinates; break; }
        REC_RELEASE(output);
    }
    if (output && SUCCEEDED(IDXGIOutput_QueryInterface(output, &IID_IDXGIOutput1, (void **)&output1))) hr = IDXGIOutput1_DuplicateOutput(output1, (IUnknown *)s->dev, &s->dup);
    REC_RELEASE(output1); REC_RELEASE(output);
    if (FAILED(hr)) { rec_log(s->r, "desktop duplication unavailable (0x%08lx)", (unsigned long)hr); return -1; }
    s->source = 2; return 0;
}
/* The fallback copies the screen only while the game is in front, so the
 * desktop and other windows are never recorded. */
static void rec_dup_frame(RecSession *s) {
    DXGI_OUTDUPL_FRAME_INFO info; IDXGIResource *resource = NULL;
    HRESULT hr = IDXGIOutputDuplication_AcquireNextFrame(s->dup, 0, &info, &resource);
    if (hr == DXGI_ERROR_WAIT_TIMEOUT) return;
    if (FAILED(hr)) { if (hr == DXGI_ERROR_ACCESS_LOST) s->restart = 1; return; }
    HWND front = GetForegroundWindow();
    if (s->r->test_monitor || (front && GetAncestor(front, GA_ROOT) == s->hwnd)) {
        ID3D11Texture2D *texture = NULL;
        if (SUCCEEDED(IDXGIResource_QueryInterface(resource, &IID_ID3D11Texture2D, (void **)&texture))) {
            D3D11_TEXTURE2D_DESC d; ID3D11Texture2D_GetDesc(texture, &d);
            LONG x = s->client_offset.x + s->geo.x, y = s->client_offset.y + s->geo.y;
            if (x >= 0 && y >= 0 && x + s->geo.w <= (LONG)d.Width && y + s->geo.h <= (LONG)d.Height) {
                D3D11_BOX box = {(UINT)x, (UINT)y, 0, (UINT)(x + s->geo.w), (UINT)(y + s->geo.h), 1};
                ID3D11DeviceContext_CopySubresourceRegion(s->ctx, (ID3D11Resource *)s->crop, 0, 0, 0, 0, (ID3D11Resource *)texture, 0, &box);
                s->have_image = 1;
            }
            REC_RELEASE(texture);
        }
    }
    REC_RELEASE(resource); IDXGIOutputDuplication_ReleaseFrame(s->dup);
}
/* The crop converted to NV12 in a free ring texture, as a sample for the encoder. */
static IMFSample *rec_frame_sample(RecSession *s) {
    int slot = -1;
    for (int k = 0; k < REC_RING; ++k) { int i = (s->next_slot + k) % REC_RING; if (!InterlockedCompareExchange(&s->busy[i], 0, 0)) { slot = i; break; } }
    if (slot < 0) return NULL;
    s->next_slot = (slot + 1) % REC_RING;
    D3D11_VIDEO_PROCESSOR_STREAM stream = {0}; stream.Enable = TRUE; stream.pInputSurface = s->crop_view;
    RECT src = {0, 0, s->geo.w, s->geo.h}, dst = {0, 0, s->out_w, s->out_h};
    ID3D11VideoContext_VideoProcessorSetStreamSourceRect(s->vctx, s->vp, 0, TRUE, &src);
    ID3D11VideoContext_VideoProcessorSetStreamDestRect(s->vctx, s->vp, 0, TRUE, &dst);
    ID3D11VideoContext_VideoProcessorSetOutputTargetRect(s->vctx, s->vp, TRUE, &dst);
    if (FAILED(ID3D11VideoContext_VideoProcessorBlt(s->vctx, s->vp, s->nv12_view[slot], 0, 1, &stream))) return NULL;
    IMFSample *sample = NULL; IMFMediaBuffer *buffer = NULL;
    if (s->software_input) {
        D3D11_MAPPED_SUBRESOURCE map; BYTE *data = NULL; DWORD size = (DWORD)(s->out_w * s->out_h * 3 / 2);
        ID3D11DeviceContext_CopyResource(s->ctx, (ID3D11Resource *)s->staging, (ID3D11Resource *)s->nv12[slot]);
        if (FAILED(MFCreateSample(&sample)) || FAILED(MFCreateMemoryBuffer(size, &buffer))) { REC_RELEASE(sample); REC_RELEASE(buffer); return NULL; }
        if (SUCCEEDED(ID3D11DeviceContext_Map(s->ctx, (ID3D11Resource *)s->staging, 0, D3D11_MAP_READ, 0, &map)) && SUCCEEDED(IMFMediaBuffer_Lock(buffer, &data, NULL, NULL))) {
            for (int row = 0; row < s->out_h * 3 / 2; ++row) memcpy(data + (size_t)row * s->out_w, (BYTE *)map.pData + (size_t)row * map.RowPitch, (size_t)s->out_w);
            IMFMediaBuffer_Unlock(buffer); IMFMediaBuffer_SetCurrentLength(buffer, size);
            ID3D11DeviceContext_Unmap(s->ctx, (ID3D11Resource *)s->staging, 0);
        }
        IMFSample_AddBuffer(sample, buffer); IMFMediaBuffer_Release(buffer);
        return sample;
    }
    IMFTrackedSample *tracked = NULL;
    if (FAILED(MFCreateVideoSampleFromSurface(NULL, &sample)) || FAILED(MFCreateDXGISurfaceBuffer(&IID_ID3D11Texture2D, (IUnknown *)s->nv12[slot], 0, FALSE, &buffer))) { REC_RELEASE(sample); REC_RELEASE(buffer); return NULL; }
    IMFSample_AddBuffer(sample, buffer); IMFMediaBuffer_Release(buffer);
    if (SUCCEEDED(IMFSample_QueryInterface(sample, &IID_IMFTrackedSample, (void **)&tracked))) {
        InterlockedExchange(&s->busy[slot], 1);
        IMFTrackedSample_SetAllocator(tracked, &s->done[slot].iface, NULL); IMFTrackedSample_Release(tracked);
    }
    return sample;
}

static void rec_session_free(RecSession *s) {
    rec_wgc_close(s); REC_RELEASE(s->dup);
    while (s->npending) IMFSample_Release(s->pending[--s->npending]);
    rec_audio_close(&s->game); rec_audio_close(&s->mic);
    free(s->game.ring); free(s->mic.ring);
    if (s->venc) { IMFTransform_ProcessMessage(s->venc, MFT_MESSAGE_NOTIFY_END_STREAMING, 0); }
    if (s->vevents) { IMFShutdown *sd = NULL; if (SUCCEEDED(IMFTransform_QueryInterface(s->venc, &IID_IMFShutdown, (void **)&sd))) { IMFShutdown_Shutdown(sd); IMFShutdown_Release(sd); } }
    REC_RELEASE(s->vevents); REC_RELEASE(s->venc); REC_RELEASE(s->vtype);
    for (int i = 0; i < 3; ++i) { REC_RELEASE(s->aac[i]); REC_RELEASE(s->atype[i]); }
    for (int i = 0; i < REC_RING; ++i) { REC_RELEASE(s->nv12_view[i]); REC_RELEASE(s->nv12[i]); }
    REC_RELEASE(s->staging); REC_RELEASE(s->crop_view); REC_RELEASE(s->crop); REC_RELEASE(s->vp); REC_RELEASE(s->venum);
    REC_RELEASE(s->vctx); REC_RELEASE(s->vdev); REC_RELEASE(s->manager); REC_RELEASE(s->ctx); REC_RELEASE(s->dev);
}
/* Ends the encoder's stream and writes what it still holds. */
static void rec_session_drain(RecSession *s) {
    if (!s->venc) return;
    IMFTransform_ProcessMessage(s->venc, MFT_MESSAGE_NOTIFY_END_OF_STREAM, 0);
    IMFTransform_ProcessMessage(s->venc, MFT_MESSAGE_COMMAND_DRAIN, 0);
    ULONGLONG until = GetTickCount64() + 2000;
    if (s->async) {
        while (GetTickCount64() < until) {
            IMFMediaEvent *event = NULL;
            if (FAILED(IMFMediaEventGenerator_GetEvent(s->vevents, MF_EVENT_FLAG_NO_WAIT, &event)) || !event) { Sleep(2); continue; }
            MediaEventType type = MEUnknown; IMFMediaEvent_GetType(event, &type); IMFMediaEvent_Release(event);
            if (type == METransformHaveOutput) rec_video_drain_outputs(s, 1);
            else if (type == METransformDrainComplete) break;
        }
    } else rec_video_drain_outputs(s, 1);
}

/* One capture session: the game window from start to close, at one size. */
static int rec_session_run(Recorder *r, HWND hwnd, DWORD pid) {
    RecSession *s = calloc(1, sizeof(*s)); if (!s) return -1;
    s->r = r; s->hwnd = hwnd; s->pid = pid; s->id = ++r->sessions;
    s->game.label = "game audio"; s->game.loopback = 1; s->game.pid = r->test_device_audio ? 0 : pid; s->mic.label = "microphone";
    s->game.ring = calloc((size_t)REC_AUDIO_RING * 2, sizeof(float)); s->mic.ring = calloc((size_t)REC_AUDIO_RING * 2, sizeof(float));
    for (int i = 0; i < REC_RING; ++i) { s->done[i].iface.lpVtbl = &rec_done_vtbl; s->done[i].busy = &s->busy[i]; }
    int result = -1; HRESULT hr;
    IDXGIFactory1 *factory = NULL; IDXGIAdapter1 *adapter = NULL;
    HMONITOR monitor = r->test_monitor ? r->test_monitor : MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    /* The adapter driving the game's monitor, so capture, conversion and
     * encoding stay on one GPU. */
    if (!s->game.ring || !s->mic.ring || FAILED(CreateDXGIFactory1(&IID_IDXGIFactory1, (void **)&factory))) goto done;
    for (UINT i = 0; !adapter && IDXGIFactory1_EnumAdapters1(factory, i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i) {
        IDXGIOutput *output = NULL; int match = 0;
        for (UINT k = 0; IDXGIAdapter1_EnumOutputs(adapter, k, &output) != DXGI_ERROR_NOT_FOUND; ++k) {
            DXGI_OUTPUT_DESC d; IDXGIOutput_GetDesc(output, &d); if (d.Monitor == monitor) match = 1; REC_RELEASE(output);
        }
        if (!match) REC_RELEASE(adapter);
    }
    if (!adapter && FAILED(IDXGIFactory1_EnumAdapters1(factory, 0, &adapter))) goto done;
    { DXGI_ADAPTER_DESC1 ad; IDXGIAdapter1_GetDesc1(adapter, &ad); s->luid = ad.AdapterLuid;
      char name[128]; WideCharToMultiByte(CP_UTF8, 0, ad.Description, -1, name, sizeof(name), NULL, NULL); rec_log(r, "capture adapter: %s", name); }
    D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
    hr = D3D11CreateDevice((IDXGIAdapter *)adapter, D3D_DRIVER_TYPE_UNKNOWN, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_VIDEO_SUPPORT,
                           levels, 2, D3D11_SDK_VERSION, &s->dev, NULL, &s->ctx);
    if (FAILED(hr)) { rec_log(r, "no Direct3D 11 video device (0x%08lx)", (unsigned long)hr); goto done; }
    ID3D10Multithread *mt = NULL;
    if (SUCCEEDED(ID3D11DeviceContext_QueryInterface(s->ctx, &IID_ID3D10Multithread, (void **)&mt))) { ID3D10Multithread_SetMultithreadProtected(mt, TRUE); ID3D10Multithread_Release(mt); }
    if (FAILED(MFCreateDXGIDeviceManager(&s->token, &s->manager)) || FAILED(IMFDXGIDeviceManager_ResetDevice(s->manager, (IUnknown *)s->dev, s->token)) ||
        FAILED(ID3D11Device_QueryInterface(s->dev, &IID_ID3D11VideoDevice, (void **)&s->vdev)) ||
        FAILED(ID3D11DeviceContext_QueryInterface(s->ctx, &IID_ID3D11VideoContext, (void **)&s->vctx))) goto done;
    if (rec_wgc_open(s) && rec_dup_open(s, adapter, monitor)) goto done;
    rec_log(r, "capture: %s", s->source == 1 ? "window capture" : "desktop duplication of the game's monitor while the game is in front");
    if (rec_client_box(s) || recorder_crop(s->client_w, s->client_h, &s->geo)) { rec_log(r, "the game window has no usable size yet"); goto done; }
    s->out_w = s->geo.out_w; s->out_h = s->geo.out_h;
    rec_log(r, "client area %dx%d, recording %dx%d at %d,%d as %dx%d", s->client_w, s->client_h, s->geo.w, s->geo.h, s->geo.x, s->geo.y, s->out_w, s->out_h);
    for (int i = 0; i < REC_RING; ++i) {
        D3D11_TEXTURE2D_DESC d = {0};
        d.Width = (UINT)s->out_w; d.Height = (UINT)s->out_h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_NV12;
        d.SampleDesc.Count = 1; d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_RENDER_TARGET;
        if (FAILED(ID3D11Device_CreateTexture2D(s->dev, &d, NULL, &s->nv12[i]))) goto done;
    }
    if (rec_view_create(s) || rec_encoder_open(s) || rec_audio_encoders(s)) goto done;
    if (s->software_input) {
        D3D11_TEXTURE2D_DESC d = {0};
        d.Width = (UINT)s->out_w; d.Height = (UINT)s->out_h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_NV12;
        d.SampleDesc.Count = 1; d.Usage = D3D11_USAGE_STAGING; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        if (FAILED(ID3D11Device_CreateTexture2D(s->dev, &d, NULL, &s->staging))) goto done;
    }
    s->qpf = rec_qpf(); s->t0_qpc = rec_qpc(); s->t0_epoch = rec_epoch(); s->t0_100ns = (LONGLONG)((double)s->t0_qpc * REC_TICKS / (double)s->qpf);
    EnterCriticalSection(&r->lock); s->use_mic = r->settings.mic; LeaveCriticalSection(&r->lock);
    rec_audio_open(r, &s->game);
    if (s->use_mic) rec_audio_open(r, &s->mic);
    InterlockedExchange(&r->capturing, 1);
    HANDLE timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    LONGLONG last_index = -1; ULONGLONG next_check = GetTickCount64() + 500; double end = r->test_seconds > 0 ? rec_epoch() + r->test_seconds : 0;
    while (WaitForSingleObject(r->stop, 0) == WAIT_TIMEOUT && !s->restart) {
        LONGLONG now = rec_qpc() - s->t0_qpc, index = now * REC_FPS / s->qpf;
        if (index <= last_index) {
            rec_video_events(s);
            LONGLONG wait = ((last_index + 1) * s->qpf / REC_FPS - now) * REC_TICKS / s->qpf;
            if (wait > 20000) wait = 20000;
            if (timer && wait > 0) { LARGE_INTEGER due; due.QuadPart = -wait; SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE); WaitForSingleObject(timer, 20); }
            else Sleep(1);
            continue;
        }
        last_index = index;
        if (GetTickCount64() >= next_check) {
            next_check = GetTickCount64() + 500;
            if (end > 0 && rec_epoch() >= end) break;
            if (!r->test_monitor && !IsWindow(hwnd)) break;
            EnterCriticalSection(&r->lock); int enabled = r->settings.enabled, mic = r->settings.mic; LeaveCriticalSection(&r->lock);
            if (!enabled) break;
            RecorderCrop geo;
            if (!rec_client_box(s) && !recorder_crop(s->client_w, s->client_h, &geo)) {
                if (geo.out_w != s->out_w || geo.out_h != s->out_h) { rec_log(r, "the game window changed size; starting a new recording"); s->restart = 1; break; }
                if (geo.w != s->geo.w || geo.h != s->geo.h) { s->geo = geo; if (rec_view_create(s)) break; }
                s->geo = geo;
            }
            if (mic && !s->mic.active && !s->mic.retry) rec_audio_open(r, &s->mic);
            if (!mic && s->mic.active) rec_audio_close(&s->mic);
            s->use_mic = mic;
        }
        if (s->source == 1) rec_wgc_frame(s); else rec_dup_frame(s);
        LONGLONG now100 = (LONGLONG)((double)rec_qpc() * REC_TICKS / (double)s->qpf);
        rec_audio_poll(r, &s->game, s->t0_100ns, now100, s->mix_pos);
        rec_audio_poll(r, &s->mic, s->t0_100ns, now100, s->mix_pos);
        IMFSample *sample = rec_frame_sample(s);
        if (sample) {
            IMFSample_SetSampleTime(sample, index * REC_TICKS / REC_FPS); IMFSample_SetSampleDuration(sample, REC_TICKS / REC_FPS);
            rec_video_feed(s, sample); IMFSample_Release(sample);
        } else { ++s->frames_dropped; ++s->frames_busy; rec_video_events(s); }
        rec_audio_mix(s, now100);
    }
    if (timer) CloseHandle(timer);
    rec_session_drain(s);
    LONGLONG final_pts = (rec_qpc() - s->t0_qpc) * REC_TICKS / s->qpf;
    if (s->closing.w) rec_segment_close(s, &s->closing, s->closing.boundary);
    if (s->cur.w) rec_segment_close(s, &s->cur, final_pts);
    rec_log(r, "session %d ended: %lld frames encoded, %lld dropped (%lld with no free frame)", s->id, s->frames_in, s->frames_dropped, s->frames_busy);
    result = s->restart ? 1 : 0;
done:
    InterlockedExchange(&r->capturing, 0);
    REC_RELEASE(adapter); REC_RELEASE(factory);
    rec_session_free(s); free(s);
    return result;
}

/* ---- clips: segments remuxed without re-encoding ---- */
/* The tracks of an MP4 the recorder wrote, in file order: track ID, whether it
 * is video, and its first sample sizes. Media Foundation's MP4 reader lists
 * streams in its own order and its stream identifiers are not track IDs, so a
 * reader stream is matched to its track by those sizes. */
typedef struct { DWORD id; int video, n; DWORD sizes[4]; } RecTrack;
static unsigned rec_be32(const unsigned char *p) { return (unsigned)p[0] << 24 | (unsigned)p[1] << 16 | (unsigned)p[2] << 8 | p[3]; }
static int rec_mp4_box(FILE *f, long long end, const char *want, long long *start, long long *stop) {
    unsigned char h[16];
    while (_ftelli64(f) + 8 <= end && fread(h, 1, 8, f) == 8) {
        long long size = rec_be32(h), at = _ftelli64(f) - 8; int header = 8;
        if (size == 1) { if (fread(h + 8, 1, 8, f) != 8) return -1; size = (long long)rec_be32(h + 8) << 32 | rec_be32(h + 12); header = 16; }
        if (size == 0) size = end - at;
        if (size < header || at + size > end) return -1;
        if (!memcmp(h + 4, want, 4)) { *start = at + header; *stop = at + size; return 0; }
        _fseeki64(f, at + size, SEEK_SET);
    }
    return -1;
}
static int rec_mp4_tracks(const char *path, RecTrack *tracks, int cap) {
    FILE *f = open_file(path, "rb"); int n = 0; long long moov, moov_end, end;
    if (!f) return 0;
    _fseeki64(f, 0, SEEK_END); end = _ftelli64(f); _fseeki64(f, 0, SEEK_SET);
    if (rec_mp4_box(f, end, "moov", &moov, &moov_end)) { fclose(f); return 0; }
    long long at = moov, trak, trak_end;
    while (n < cap && (_fseeki64(f, at, SEEK_SET), !rec_mp4_box(f, moov_end, "trak", &trak, &trak_end))) {
        RecTrack *t = &tracks[n]; memset(t, 0, sizeof(*t)); long long a, b, c, d2, e, g; unsigned char buf[64];
        _fseeki64(f, trak, SEEK_SET);
        if (!rec_mp4_box(f, trak_end, "tkhd", &a, &b) && fread(buf, 1, 24, f) == 24) t->id = rec_be32(buf[0] ? buf + 20 : buf + 12);
        _fseeki64(f, trak, SEEK_SET);
        if (!rec_mp4_box(f, trak_end, "mdia", &a, &b)) {
            long long mdia = a, mdia_end = b;
            if (!rec_mp4_box(f, mdia_end, "hdlr", &c, &d2) && fread(buf, 1, 12, f) == 12) t->video = !memcmp(buf + 8, "vide", 4);
            _fseeki64(f, mdia, SEEK_SET);
            if (!rec_mp4_box(f, mdia_end, "minf", &c, &d2) && !rec_mp4_box(f, d2, "stbl", &e, &g) && !rec_mp4_box(f, g, "stsz", &a, &b) && fread(buf, 1, 12 + 16, f) >= 12) {
                unsigned fixed = rec_be32(buf + 4), count = rec_be32(buf + 8);
                for (unsigned k = 0; k < 4 && k < count; ++k) t->sizes[t->n++] = fixed ? fixed : rec_be32(buf + 12 + 4 * k);
            }
        }
        ++n; at = trak_end;
    }
    fclose(f); return n;
}

static int rec_clip_write(Recorder *r, RecSegment **group, int n, double from, double to, const char *path) {
    wchar_t *wpath = rec_url(path); IMFSinkWriter *writer = NULL; IMFAttributes *attrs = NULL; int ok = 0, streams = 0, failures = 0;
    LONGLONG base = group[0]->start_pts, stop = (LONGLONG)((to - group[0]->start) * REC_TICKS) + base;
    (void)from;
    if (!wpath || FAILED(MFCreateAttributes(&attrs, 3))) goto done;
    IMFAttributes_SetGUID(attrs, &MF_TRANSCODE_CONTAINERTYPE, &MFTranscodeContainerType_MPEG4);
    IMFAttributes_SetUINT32(attrs, &MF_READWRITE_DISABLE_CONVERTERS, TRUE);
    for (int g = 0; g < n; ++g) {
        wchar_t *source = rec_url(group[g]->path); IMFSourceReader *reader = NULL;
        HRESULT made = source ? MFCreateSourceReaderFromURL(source, NULL, &reader) : E_OUTOFMEMORY;
        if (FAILED(made)) { rec_log(r, "clip: cannot read a buffer segment (0x%08lx)", (unsigned long)made); free(source); continue; }
        free(source);
        IMFSourceReader_SetStreamSelection(reader, (DWORD)MF_SOURCE_READER_ALL_STREAMS, TRUE);
        int video_done = 0;
        /* Each reader stream goes to the clip stream of its own MP4 track, so
         * video, mix, game and microphone keep their places. */
        RecTrack tracks[8]; int ntracks = rec_mp4_tracks(group[g]->path, tracks, 8), used[8] = {0}, video = -1;
        int order[8]; DWORD count = 0;
        for (DWORD i = 0; i < 8; ++i) {
            IMFMediaType *type = NULL; GUID major = GUID_NULL;
            if (FAILED(IMFSourceReader_GetNativeMediaType(reader, i, 0, &type))) break;
            IMFMediaType_GetMajorType(type, &major); IMFMediaType_Release(type);
            int is_video = IsEqualGUID(&major, &MFMediaType_Video), match = -1;
            DWORD first[4]; int nfirst = 0;
            /* A second reader looks at the first samples, so the one that
             * copies them starts untouched. */
            IMFSourceReader *probe = NULL; wchar_t *probe_url = is_video ? NULL : rec_url(group[g]->path);
            if (probe_url && SUCCEEDED(MFCreateSourceReaderFromURL(probe_url, NULL, &probe))) {
                IMFSourceReader_SetStreamSelection(probe, (DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE);
                IMFSourceReader_SetStreamSelection(probe, i, TRUE);
                while (nfirst < 4) {
                    DWORD got_index = 0, got_flags = 0; LONGLONG got_ts = 0; IMFSample *first_sample = NULL;
                    if (FAILED(IMFSourceReader_ReadSample(probe, i, 0, &got_index, &got_flags, &got_ts, &first_sample)) || !first_sample) break;
                    IMFSample_GetTotalLength(first_sample, &first[nfirst++]); IMFSample_Release(first_sample);
                }
                IMFSourceReader_Release(probe);
            }
            free(probe_url);
            int guess = ntracks == 4 ? 3 - (int)i : -1, candidates = 0;
            for (int k = 0; k < ntracks; ++k) {
                if (used[k] || tracks[k].video != is_video) continue;
                int same = is_video || nfirst > 0;
                for (int m = 0; same && !is_video && m < nfirst && m < tracks[k].n; ++m) if (tracks[k].sizes[m] != first[m]) same = 0;
                if (!same) continue;
                ++candidates;
                if (match < 0 || k == guess) match = k;
            }
            /* Where the sizes do not decide (or match nothing), the reader's
             * observed order, the reverse of the file's, does. */
            if (match < 0 && guess >= 0 && !used[guess]) match = guess;
            (void)candidates;
            if (match < 0 || match >= 8) match = (int)i;
            used[match] = 1; order[i] = (int)(tracks[match].id ? tracks[match].id - 1 : (DWORD)match);
            if (is_video) video = order[i];
            ++count;
        }
        for (DWORD i = count; i < 8; ++i) order[i] = 99;
        if (!writer) {
            HRESULT hr = MFCreateSinkWriterFromURL(wpath, NULL, attrs, &writer);
            if (FAILED(hr)) { rec_log(r, "clip: cannot create the file (0x%08lx)", (unsigned long)hr); IMFSourceReader_Release(reader); goto done; }
            for (int want = 0;; ++want) {
                DWORD i = 0; while (i < 8 && order[i] != want) ++i;
                IMFMediaType *type = NULL; DWORD index = 0;
                if (i == 8 || FAILED(IMFSourceReader_GetNativeMediaType(reader, i, 0, &type))) break;
                hr = IMFSinkWriter_AddStream(writer, type, &index);
                if (SUCCEEDED(hr)) hr = IMFSinkWriter_SetInputMediaType(writer, index, type, NULL);
                IMFMediaType_Release(type);
                if (FAILED(hr)) { rec_log(r, "clip: stream %lu refused (0x%08lx)", (unsigned long)i, (unsigned long)hr); IMFSourceReader_Release(reader); goto done; }
                ++streams;
            }
            if (!streams || FAILED(hr = IMFSinkWriter_BeginWriting(writer))) { rec_log(r, "clip: cannot start writing (0x%08lx)", (unsigned long)hr); IMFSourceReader_Release(reader); goto done; }
        }
        LONGLONG offset = group[g]->start_pts - base;
        for (;;) {
            DWORD index = 0, flags = 0; LONGLONG ts = 0; IMFSample *sample = NULL;
            HRESULT got = IMFSourceReader_ReadSample(reader, (DWORD)MF_SOURCE_READER_ANY_STREAM, 0, &index, &flags, &ts, &sample);
            if (FAILED(got)) { rec_log(r, "clip: read stopped (0x%08lx)", (unsigned long)got); break; }
            if (flags & MF_SOURCE_READERF_ENDOFSTREAM && !sample) {
                int more = 0;
                for (DWORD i = 0; i < (DWORD)streams; ++i) { BOOL selected = FALSE; if (SUCCEEDED(IMFSourceReader_GetStreamSelection(reader, i, &selected)) && selected && i != index) more = 1; }
                IMFSourceReader_SetStreamSelection(reader, index, FALSE);
                if (!more) break;
                continue;
            }
            if (!sample) continue;
            LONGLONG at = ts + offset;
            /* Video stops at its first frame past the end, in decode order, so
             * no kept frame refers to one that was left out. */
            int out = index < 8 ? order[index] : 99;
            if (out == video && at + base >= stop) video_done = 1;
            if (at + base < stop && out < streams && !(out == video && video_done)) {
                IMFSample_SetSampleTime(sample, at);
                LONGLONG dts = 0; if (SUCCEEDED(IMFSample_GetUINT64(sample, &MFSampleExtension_DecodeTimestamp, (UINT64 *)&dts))) IMFSample_SetUINT64(sample, &MFSampleExtension_DecodeTimestamp, (UINT64)(dts + offset));
                HRESULT put = IMFSinkWriter_WriteSample(writer, (DWORD)out, sample);
                if (SUCCEEDED(put)) ok = 1; else if (!failures++) rec_log(r, "clip: a sample was refused (0x%08lx) on stream %lu", (unsigned long)put, (unsigned long)index);
            }
            IMFSample_Release(sample);
        }
        IMFSourceReader_Release(reader);
    }
    if (writer) { HRESULT fin = IMFSinkWriter_Finalize(writer); if (FAILED(fin)) { rec_log(r, "clip: finalize failed (0x%08lx)", (unsigned long)fin); ok = 0; } }
done:
    REC_RELEASE(writer); REC_RELEASE(attrs); free(wpath);
    if (!ok) rec_log(r, "could not write a clip");
    return ok ? 0 : -1;
}
static int rec_unique(char *path, const char *folder, const char *name) {
    if (addon_join(path, folder, name)) return -1;
    for (int i = 2; addon_kind(path) != 0 && i < 100; ++i) {
        char alt[300]; size_t n = strlen(name) - 4;
        snprintf(alt, sizeof(alt), "%.*s (%d).mp4", (int)n, name, i);
        if (addon_join(path, folder, alt)) return -1;
    }
    return addon_kind(path) == 0 ? 0 : -1;
}
/* Deletes the oldest clips the recorder made once the folder passes the cap. */
static void rec_cap(Recorder *r, const char *folder, double cap_gb) {
    enum { MAXC = 4096 };
    char (*names)[260] = malloc(MAXC * 260); unsigned long long *sizes = malloc(MAXC * sizeof(*sizes)); long long *times = malloc(MAXC * sizeof(*times)); int *drop = malloc(MAXC * sizeof(int));
    char *pattern = malloc(PATH_CAP); int n = 0;
    if (!names || !sizes || !times || !drop || !pattern || addon_join(pattern, folder, "*.mp4")) goto done;
    wchar_t *w = wide_path(pattern); WIN32_FIND_DATAW data = {0}; HANDLE find = w ? FindFirstFileW(w, &data) : INVALID_HANDLE_VALUE; free(w);
    if (find == INVALID_HANDLE_VALUE) goto done;
    do {
        if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY || n >= MAXC) continue;
        if (!WideCharToMultiByte(CP_UTF8, 0, data.cFileName, -1, names[n], 260, NULL, NULL) || !recorder_is_clip_name(names[n])) continue;
        sizes[n] = ((unsigned long long)data.nFileSizeHigh << 32) | data.nFileSizeLow;
        times[n] = (long long)(((unsigned long long)data.ftLastWriteTime.dwHighDateTime << 32) | data.ftLastWriteTime.dwLowDateTime); ++n;
    } while (FindNextFileW(find, &data));
    FindClose(find);
    if (recorder_cap_select(sizes, times, n, cap_gb, drop))
        for (int i = 0; i < n; ++i) if (drop[i] && !addon_join(pattern, folder, names[i])) { remove_file(pattern); rec_log(r, "storage limit: deleted %s", names[i]); }
done:
    free(names); free(sizes); free(times); free(drop); free(pattern);
}
static void rec_clip(Recorder *r, const RecClipJob *job) {
    RecorderSettings settings; EnterCriticalSection(&r->lock); settings = r->settings; LeaveCriticalSection(&r->lock);
    char *folder = malloc(PATH_CAP), *path = malloc(PATH_CAP), *part = malloc(PATH_CAP);
    RecSegment *group[256]; int n = 0, written = 0;
    if (!folder || !path || !part || rec_folder(&settings, folder) || mkdir_tree(folder)) { rec_log(r, "the recordings folder is not writable"); goto done; }
    EnterCriticalSection(&r->lock);
    RecSegment *all[512]; int count = 0;
    for (RecSegment *g = r->segments; g && count < 512; g = g->next) if (g->closed == 1 && g->end > job->from && g->start < job->to) all[count++] = g;
    LeaveCriticalSection(&r->lock);
    /* The segment holding the clip's start begins on a keyframe at or before it. */
    for (int i = 0; i <= count; ++i) {
        int split = i == count || (n && (all[i]->session != group[n - 1]->session || all[i]->w != group[n - 1]->w || all[i]->h != group[n - 1]->h));
        if (split && n) {
            time_t t = (time_t)job->fight.start; struct tm local; localtime_s(&local, &t);
            char name[300]; recorder_clip_name(name, sizeof(name), &local, &job->fight);
            if (!rec_unique(path, folder, name) && snprintf(part, PATH_CAP, "%s.partial", path) < PATH_CAP &&
                !rec_clip_write(r, group, n, job->from, job->to, part) && !replace_file(part, path)) { rec_log(r, "saved %s", name); ++written; }
            else remove_file(part);
            n = 0;
        }
        if (i < count && n < 256) group[n++] = all[i];
    }
    if (!written) rec_log(r, "a fight ended but no recording covered it");
    else rec_cap(r, folder, settings.cap_gb);
done:
    free(folder); free(path); free(part);
}

/* ---- the control loop: settings, the game window, the combat log ---- */
typedef struct { char path[PATH_CAP]; HANDLE file; LONGLONG pos; char carry[4096]; size_t carried; ULONGLONG next_scan; int scanned; } RecTail;
static void rec_tail_lines(Recorder *r, RecTail *t, double *last_line) {
    if (GetTickCount64() >= t->next_scan) {
        t->next_scan = GetTickCount64() + 2000;
        char *pattern = malloc(PATH_CAP), *newest = malloc(PATH_CAP); FILETIME best = {0}; int found = 0;
        if (pattern && newest && !addon_join(pattern, r->game, "Logs/WoWCombatLog*.txt")) {
            wchar_t *w = wide_path(pattern); WIN32_FIND_DATAW data = {0}; HANDLE find = w ? FindFirstFileW(w, &data) : INVALID_HANDLE_VALUE; free(w);
            if (find != INVALID_HANDLE_VALUE) {
                do {
                    char name[512];
                    if (CompareFileTime(&data.ftCreationTime, &best) > 0 && WideCharToMultiByte(CP_UTF8, 0, data.cFileName, -1, name, sizeof(name), NULL, NULL) &&
                        !addon_join(pattern, r->game, "Logs") && !addon_join(newest, pattern, name)) { best = data.ftCreationTime; found = 1; }
                } while (FindNextFileW(find, &data));
                FindClose(find);
            }
        }
        int first = !t->scanned; t->scanned = 1;
        if (found && strcmp(newest, t->path)) {
            if (t->file) CloseHandle(t->file);
            wchar_t *w = wide_path(newest);
            t->file = w ? CreateFileW(w, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL) : INVALID_HANDLE_VALUE;
            free(w);
            if (t->file == INVALID_HANDLE_VALUE) { t->file = NULL; t->path[0] = 0; }
            else {
                strcpy(t->path, newest); t->carried = 0; t->pos = 0;
                /* A log that was already there when recording started is read
                 * from its end; one that appears later from its start. */
                LARGE_INTEGER size; if (first && GetFileSizeEx(t->file, &size)) t->pos = size.QuadPart;
            }
        }
        free(pattern); free(newest);
    }
    if (!t->file) return;
    char buffer[65536];
    for (int rounds = 0; rounds < 64; ++rounds) {
        LARGE_INTEGER at; at.QuadPart = t->pos; DWORD got = 0;
        if (!SetFilePointerEx(t->file, at, NULL, FILE_BEGIN) || !ReadFile(t->file, buffer, sizeof(buffer), &got, NULL) || !got) return;
        t->pos += got;
        size_t start = 0;
        for (size_t i = 0; i < got; ++i) {
            if (buffer[i] != '\n') continue;
            RecLogLine line; RecFightResult done; int parsed;
            if (t->carried) {
                size_t take = i - start < sizeof(t->carry) - t->carried ? i - start : sizeof(t->carry) - t->carried;
                memcpy(t->carry + t->carried, buffer + start, take);
                parsed = !recorder_parse_line(t->carry, t->carried + take, &line); t->carried = 0;
            } else parsed = !recorder_parse_line(buffer + start, i - start, &line);
            start = i + 1;
            if (!parsed) continue;
            if (line.t > *last_line) *last_line = line.t;
            if (recorder_fight_line(&r->fight, &line, &done) && recorder_fight_worth(&done) && r->njobs < 8) {
                RecClipJob *job = &r->jobs[r->njobs++]; job->fight = done; job->from = done.start - REC_PREROLL; job->to = done.end + REC_POSTROLL;
                rec_log(r, "fight closed: %.1f s, %d opponents%s", done.end - done.start, done.nopp, done.died ? ", died" : done.won ? ", won" : "");
            }
        }
        if (start < got) {
            size_t rest = got - start; if (rest > sizeof(t->carry) - t->carried) rest = sizeof(t->carry) - t->carried;
            memcpy(t->carry + t->carried, buffer + start, rest); t->carried += rest;
        }
    }
}
static void rec_retain(Recorder *r) {
    double now = rec_epoch(), needed = -1;
    if (r->fight.open) needed = r->fight.cur.start - REC_PREROLL;
    for (int i = 0; i < r->njobs; ++i) if (needed < 0 || r->jobs[i].from < needed) needed = r->jobs[i].from;
    EnterCriticalSection(&r->lock);
    for (RecSegment **p = &r->segments; *p;) {
        RecSegment *g = *p;
        if (g->closed && recorder_segment_expired(g->end, now, needed)) { remove_file(g->path); *p = g->next; free(g); }
        else p = &g->next;
    }
    LeaveCriticalSection(&r->lock);
}
typedef struct { Recorder *r; HWND hwnd; DWORD pid; HANDLE done; volatile LONG finished, result; } RecCapture;
static DWORD WINAPI rec_capture_thread(void *arg) {
    RecCapture *c = arg;
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    RoInitialize(RO_INIT_MULTITHREADED); MFStartup(MF_VERSION, MFSTARTUP_NOSOCKET);
    LONG result = rec_session_run(c->r, c->hwnd, c->pid);
    MFShutdown(); RoUninitialize();
    InterlockedExchange(&c->result, result); InterlockedExchange(&c->finished, 1);
    return 0;
}
static void rec_clean_temp(Recorder *r) {
    char *pattern = malloc(PATH_CAP), *path = malloc(PATH_CAP);
    if (pattern && path && !addon_join(pattern, r->temp, "*.mp4")) {
        wchar_t *w = wide_path(pattern); WIN32_FIND_DATAW data = {0}; HANDLE find = w ? FindFirstFileW(w, &data) : INVALID_HANDLE_VALUE; free(w);
        if (find != INVALID_HANDLE_VALUE) {
            do {
                char name[512];
                if (WideCharToMultiByte(CP_UTF8, 0, data.cFileName, -1, name, sizeof(name), NULL, NULL) && !addon_join(path, r->temp, name)) remove_file(path);
            } while (FindNextFileW(find, &data));
            FindClose(find);
        }
    }
    free(pattern); free(path);
}
static DWORD WINAPI rec_main(void *arg) {
    Recorder *r = arg; RecTail *tail = calloc(1, sizeof(*tail)); RecCapture *capture = NULL; HANDLE capture_thread = NULL;
    double last_line = 0; ULONGLONG next_find = 0; HWND window = NULL; DWORD pid = 0; int was_enabled = 0;
    CoInitializeEx(NULL, COINIT_MULTITHREADED); MFStartup(MF_VERSION, MFSTARTUP_NOSOCKET);
    while (tail && WaitForSingleObject(r->stop, 250) == WAIT_TIMEOUT) {
        RecorderSettings now; EnterCriticalSection(&r->lock); now = r->settings; LeaveCriticalSection(&r->lock);
        InterlockedExchange(&r->settings_changed, 0);
        if (!now.enabled) {
            /* Off: nothing is captured, read or kept. */
            if (was_enabled) { rec_log(r, "PvP recording turned off"); was_enabled = 0; }
            if (capture_thread && InterlockedCompareExchange(&capture->finished, 0, 0)) { WaitForSingleObject(capture_thread, INFINITE); CloseHandle(capture_thread); capture_thread = NULL; free(capture); capture = NULL; }
            /* Turned off mid-fight: that fight is not saved. */
            r->fight.open = 0; r->njobs = 0;
            if (!capture_thread) {
                EnterCriticalSection(&r->lock);
                while (r->segments) { RecSegment *g = r->segments; r->segments = g->next; if (g->closed) remove_file(g->path); free(g); }
                LeaveCriticalSection(&r->lock);
                if (tail->file) { CloseHandle(tail->file); memset(tail, 0, sizeof(*tail)); }
            }
            continue;
        }
        if (!was_enabled) { rec_log(r, "PvP recording on: clips go to the recordings folder, a buffer of %.0f s is kept in %s", REC_BUFFER, r->temp); was_enabled = 1; mkdir_tree(r->temp); rec_clean_temp(r); }
        if (capture_thread && InterlockedCompareExchange(&capture->finished, 0, 0)) {
            WaitForSingleObject(capture_thread, INFINITE); CloseHandle(capture_thread); capture_thread = NULL;
            if (capture->result < 0) next_find = GetTickCount64() + 30000;
            free(capture); capture = NULL; window = NULL;
        }
        if (!capture_thread && GetTickCount64() >= next_find) {
            next_find = GetTickCount64() + 2000;
            window = r->test_window ? r->test_window : rec_game_window(r->game, &pid);
            if (r->test_window) pid = r->test_pid;
            if (window && !IsIconic(window)) {
                capture = calloc(1, sizeof(*capture));
                if (capture) {
                    capture->r = r; capture->hwnd = window; capture->pid = pid;
                    capture_thread = CreateThread(NULL, 0, rec_capture_thread, capture, 0, NULL);
                    if (!capture_thread) { free(capture); capture = NULL; }
                }
            }
        }
        rec_tail_lines(r, tail, &last_line);
        RecFightResult done;
        if (recorder_fight_tick(&r->fight, rec_epoch(), &done) && recorder_fight_worth(&done) && r->njobs < 8) {
            RecClipJob *job = &r->jobs[r->njobs++]; job->fight = done; job->from = done.start - REC_PREROLL; job->to = done.end + REC_POSTROLL;
        }
        /* A clip is cut once its last second is in closed segments, or once
         * recording has stopped and nothing more will come. */
        for (int i = 0; i < r->njobs;) {
            double covered = 0;
            EnterCriticalSection(&r->lock);
            for (RecSegment *g = r->segments; g; g = g->next) if (g->closed == 1 && g->end > covered) covered = g->end;
            LeaveCriticalSection(&r->lock);
            if (covered >= r->jobs[i].to || (!capture_thread && rec_epoch() > r->jobs[i].to + 5)) {
                RecClipJob job = r->jobs[i]; memmove(&r->jobs[i], &r->jobs[i + 1], sizeof(*r->jobs) * (size_t)(r->njobs - i - 1)); --r->njobs;
                rec_clip(r, &job);
            } else ++i;
        }
        rec_retain(r);
    }
    if (capture_thread) { WaitForSingleObject(capture_thread, INFINITE); CloseHandle(capture_thread); }
    free(capture);
    for (int i = 0; i < r->njobs; ++i) rec_clip(r, &r->jobs[i]);
    r->njobs = 0;
    EnterCriticalSection(&r->lock);
    while (r->segments) { RecSegment *g = r->segments; r->segments = g->next; remove_file(g->path); free(g); }
    LeaveCriticalSection(&r->lock);
    if (tail && tail->file) CloseHandle(tail->file);
    free(tail); MFShutdown(); CoUninitialize();
    return 0;
}

static int recorder_start(Recorder *r, const char *config, const char *game, const RecorderSettings *settings) {
    memset(r, 0, sizeof(*r));
    if (strlen(config) >= PATH_CAP || strlen(game) >= PATH_CAP) return -1;
    strcpy(r->config, config); strcpy(r->game, game); r->settings = *settings;
    wchar_t temp[MAX_PATH + 1]; char utf[PATH_CAP];
    DWORD n = GetTempPathW(MAX_PATH + 1, temp);
    if (!n || n > MAX_PATH || !WideCharToMultiByte(CP_UTF8, 0, temp, -1, utf, PATH_CAP, NULL, NULL) || addon_join(r->temp, utf, "simforever-recorder")) return -1;
    InitializeCriticalSection(&r->lock);
    r->stop = CreateEventW(NULL, TRUE, FALSE, NULL);
    r->thread = r->stop ? CreateThread(NULL, 0, rec_main, r, 0, NULL) : NULL;
    if (!r->thread) { if (r->stop) CloseHandle(r->stop); DeleteCriticalSection(&r->lock); r->stop = NULL; return -1; }
    return 0;
}
static void recorder_update(Recorder *r, const RecorderSettings *settings) {
    if (!r->thread) return;
    EnterCriticalSection(&r->lock); r->settings = *settings; LeaveCriticalSection(&r->lock);
    InterlockedExchange(&r->settings_changed, 1);
}
static void recorder_stop(Recorder *r) {
    if (!r->thread) return;
    SetEvent(r->stop); WaitForSingleObject(r->thread, INFINITE);
    CloseHandle(r->thread); CloseHandle(r->stop); DeleteCriticalSection(&r->lock);
    r->thread = NULL; r->stop = NULL;
}
#endif
