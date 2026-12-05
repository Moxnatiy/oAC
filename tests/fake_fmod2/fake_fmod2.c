/* A stand-in for the FMOD Engine 2.x runtime (libfmod / libfmodstudio),
 * ours, for test_fmod2: every C function src/audio binds, with the 2.03
 * signatures (fmod.com/docs/2.03/api), recording what the adapters pass.
 * Built twice: FAKE_STUDIO 1 is libfmodstudio, 0 is libfmod. No FMOD
 * code or header is used. */

#include <string.h>

#if defined(_WIN32)
#define FAKE_EXPORT __declspec(dllexport)
#else
#define FAKE_EXPORT __attribute__((visibility("default")))
#endif

typedef int R;
typedef struct { float x, y, z; } V;
typedef struct { V position, velocity, forward, up; } A3;

/* The runtime's own header version: 2.03.12. */
#define FAKE_VERSION 0x00020312u

typedef struct {
    unsigned int createCalls;
    unsigned int acceptedVersion;
    int studioSettingsSize;
    unsigned int commandQueueSize;
    int coreSettingsSize;
    float vol0virtualvol;
    const void* attenuationSeen;
    int listenerSetCalls;
    char parameterName[64];
    float parameterValue;
    int ignoreSeekSpeed;
} FakeState;

FAKE_EXPORT FakeState fake_state;

static int handle_storage[4];
#define H(i) ((void*)&handle_storage[i])

#define STUB(name) \
    FAKE_EXPORT R name(void) { return 0; }

#if FAKE_STUDIO

FAKE_EXPORT R FMOD_Studio_System_Create(void** system, unsigned int headerversion) {
    ++fake_state.createCalls;
    if (headerversion != FAKE_VERSION) return 20; /* a header mismatch */
    fake_state.acceptedVersion = headerversion;
    *system = H(0);
    return 0;
}
FAKE_EXPORT R FMOD_Studio_System_GetCoreSystem(void* s, void** core) { (void)s; *core = H(1); return 0; }

typedef struct {
    int cbsize;
    unsigned int commandqueuesize, handleinitialsize;
    int studioupdateperiod, idlesampledatapoolsize;
    unsigned int streamingscheduledelay;
    const char* encryptionkey;
} StudioAdv;
FAKE_EXPORT R FMOD_Studio_System_SetAdvancedSettings(void* s, StudioAdv* a) {
    (void)s;
    fake_state.studioSettingsSize = a->cbsize;
    fake_state.commandQueueSize = a->commandqueuesize;
    return a->cbsize == (int)sizeof(StudioAdv) ? 0 : 31; /* FMOD_ERR_INVALID_PARAM */
}
FAKE_EXPORT R FMOD_Studio_System_GetListenerAttributes(void* s, int l, A3* a, V* att) {
    (void)s; (void)l;
    memset(a, 0, sizeof(*a));
    a->position.x = 1.0f;
    fake_state.attenuationSeen = att;
    return 0;
}
FAKE_EXPORT R FMOD_Studio_System_SetListenerAttributes(void* s, int l, const A3* a, const V* att) {
    (void)s; (void)l; (void)a;
    ++fake_state.listenerSetCalls;
    fake_state.attenuationSeen = att;
    return 0;
}
FAKE_EXPORT R FMOD_Studio_EventDescription_GetMinMaxDistance(void* d, float* mn, float* mx) {
    (void)d;
    *mn = 1.0f;
    *mx = 250.0f;
    return 0;
}
FAKE_EXPORT R FMOD_Studio_EventInstance_SetParameterByName(void* i, const char* n, float v, int ignore) {
    (void)i;
    strncpy(fake_state.parameterName, n, sizeof(fake_state.parameterName) - 1);
    fake_state.parameterValue = v;
    fake_state.ignoreSeekSpeed = ignore;
    return 0;
}
FAKE_EXPORT R FMOD_Studio_System_LoadBankFile(void* s, const char* f, unsigned int fl, void** bank) {
    (void)s; (void)f; (void)fl;
    *bank = H(2);
    return 0;
}
STUB(FMOD_Studio_System_Initialize)
STUB(FMOD_Studio_System_RegisterPlugin)
STUB(FMOD_Studio_System_Release)
STUB(FMOD_Studio_System_Update)
STUB(FMOD_Studio_System_FlushCommands)
STUB(FMOD_Studio_System_GetEventByID)
STUB(FMOD_Studio_Bank_Unload)
STUB(FMOD_Studio_EventDescription_LoadSampleData)
STUB(FMOD_Studio_EventDescription_UnloadSampleData)
STUB(FMOD_Studio_EventDescription_CreateInstance)
STUB(FMOD_Studio_EventInstance_Start)
STUB(FMOD_Studio_EventInstance_Stop)
STUB(FMOD_Studio_EventInstance_Release)
STUB(FMOD_Studio_EventInstance_SetVolume)
STUB(FMOD_Studio_EventInstance_SetPitch)
STUB(FMOD_Studio_EventInstance_Set3DAttributes)
STUB(FMOD_Studio_EventInstance_Get3DAttributes)
STUB(FMOD_Studio_EventInstance_GetPaused)
STUB(FMOD_Studio_EventInstance_SetPaused)
STUB(FMOD_Studio_EventInstance_GetPlaybackState)
STUB(FMOD_Studio_EventInstance_SetTimelinePosition)
STUB(FMOD_Studio_EventInstance_GetChannelGroup)

#else

typedef struct {
    int cbSize, maxMPEGCodecs, maxADPCMCodecs, maxXMACodecs, maxVorbisCodecs, maxAT9Codecs, maxFADPCMCodecs,
        maxOpusCodecs, ASIONumChannels;
    char** ASIOChannelList;
    int* ASIOSpeakerList;
    float vol0virtualvol;
    unsigned int defaultDecodeBufferSize;
    unsigned short profilePort;
    unsigned int geometryMaxFadeTime;
    float distanceFilterCenterFreq;
    int reverb3Dinstance, DSPBufferPoolSize, resamplerMethod;
    unsigned int randomSeed;
    int maxConvolutionThreads, maxSpatialObjects;
} CoreAdv;
FAKE_EXPORT R FMOD_System_SetAdvancedSettings(void* s, CoreAdv* a) {
    (void)s;
    fake_state.coreSettingsSize = a->cbSize;
    fake_state.vol0virtualvol = a->vol0virtualvol;
    return a->cbSize == (int)sizeof(CoreAdv) ? 0 : 31;
}
FAKE_EXPORT R FMOD_System_GetVersion(void* s, unsigned int* version, unsigned int* build) {
    (void)s;
    *version = FAKE_VERSION;
    *build = 1;
    return 0;
}
FAKE_EXPORT R FMOD_System_GetNumDrivers(void* s, int* n) { (void)s; *n = 0; return 0; }
STUB(FMOD_System_GetDriverInfo)
STUB(FMOD_System_SetDriver)
STUB(FMOD_System_GetDriver)
STUB(FMOD_System_SetSoftwareFormat)
STUB(FMOD_System_GetSoftwareFormat)
STUB(FMOD_System_SetSoftwareChannels)
STUB(FMOD_System_SetGeometrySettings)
STUB(FMOD_System_SetCallback)
STUB(FMOD_System_GetDSPBufferSize)
STUB(FMOD_System_GetMasterChannelGroup)
STUB(FMOD_System_Set3DSettings)
STUB(FMOD_System_Get3DSettings)
STUB(FMOD_System_GetGeometryOcclusion)
STUB(FMOD_System_GetOutput)
STUB(FMOD_System_CreateGeometry)
STUB(FMOD_System_CreateReverb3D)
STUB(FMOD_ChannelGroup_SetVolume)
STUB(FMOD_ChannelGroup_SetReverbProperties)
STUB(FMOD_Geometry_Release)
STUB(FMOD_Geometry_AddPolygon)
STUB(FMOD_Geometry_SetActive)
STUB(FMOD_Geometry_GetNumPolygons)
STUB(FMOD_Geometry_SetPolygonAttributes)
STUB(FMOD_Reverb3D_Release)
STUB(FMOD_Reverb3D_SetProperties)
STUB(FMOD_Reverb3D_Set3DAttributes)
STUB(FMOD_Reverb3D_Get3DAttributes)
STUB(FMOD_Reverb3D_SetActive)

#endif
