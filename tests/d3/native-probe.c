#include <exec/memory.h>
#include <proto/exec.h>
#define __NOLIBBASE__
#define __INFERENCE_LIBBASE native_base
#include <proto/inference.h>

struct D3Probe {
    struct Library *base;
    struct InfContext *context;
};

LONG D3ProbeOpen(struct D3Probe **result)
{
    if (!result)
        return INF_INVALID;
    *result = NULL;
    struct Library *native_base = OpenLibrary((CONST_STRPTR)"inference.library", INF_E4_VERSION);
    if (!native_base)
        return INF_UNSUPPORTED;
    struct InfBackendInfo info;
    ULONG capabilities = 0;
    for (ULONG i = 0; i < 8 && InfGetBackendInfo(i, &info) == INF_OK; i++)
        capabilities |= info.capabilities;
    if (!(capabilities & INF_CAP_ADVANCE) ||
        InfGetBackendInfo(99, &info) != INF_UNSUPPORTED) {
        CloseLibrary(native_base);
        return INF_UNSUPPORTED;
    }

    struct D3Probe *probe = AllocVec(sizeof(*probe), MEMF_ANY);
    if (!probe) {
        CloseLibrary(native_base);
        return INF_NO_MEMORY;
    }
    probe->base = native_base;
    LONG status = InfCreateContext(&probe->context);
    if (status != INF_OK) {
        FreeVec(probe);
        CloseLibrary(native_base);
        return status;
    }
    *result = probe;
    return INF_OK;
}

LONG D3ProbeWrongTask(struct D3Probe *probe)
{
    struct Library *native_base = probe->base;
    return !InfCompletionSignal(probe->context) && InfCloseContext(probe->context) == INF_INVALID
        ? INF_OK : INF_EXECUTION_FAILED;
}

LONG D3ProbeClose(struct D3Probe *probe)
{
    struct Library *native_base = probe->base;
    LONG status = InfCloseContext(probe->context);
    if (status == INF_OK) {
        FreeVec(probe);
        CloseLibrary(native_base);
    }
    return status;
}
