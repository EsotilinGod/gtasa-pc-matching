// DirectInput 8 for PC's input code (prerelease/dinput.h's subset), on the window layer's mouse and pads (platform.h),
// so osw.cpp's DInput_InitMouseDevice, DInput8_GetMouseState, diPadInit, initPads, diPadEnum, diPadSetRanges and
// CapturePad (kept in osw_linux.cpp as osw.cpp has them), Pad.cpp's mouse set-up and ControllerConfig.cpp's
// ReinitControls run as on PC: the same calls, the same ranges and button numbers, the same cooperative levels.
//
// What DirectInput does that the port takes on here:
// - the mouse: DIMOUSESTATE2's relative movement, wheel and buttons since the last read. The exclusive cooperative
//   level (which PC asks for in play in a full-screen mode, CMenuManager's exit) hides the cursor and keeps it in the
//   window: the window layer's relative mode while it's acquired; the non-exclusive one (the menus) leaves it free.
// - a game controller: DIJOYSTATE2 with each axis scaled to the range DIPROP_RANGE set (0 to 65535 until then, as
//   DirectInput's default), the buttons 0x80 when held, the POV hat in hundredths of a degree or 0xffffffff centred;
//   DIPROP_VIDPID the vendor and product ids ControllerConfig.cpp tests for its special pad. An unplugged pad's Poll
//   fails with DIERR_INPUTLOST and its Acquire with DIERR_GENERIC (not DIERR_INPUTLOST, which CapturePad retries).
// Keyboard input doesn't come through here: PC reads it from the window's WM_KEYDOWN/WM_KEYUP (osw_linux.cpp).
#include "platform.h"

#include <windows.h>
#include <prerelease/dinput.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern "C" {
// their documented values (dinput.h)
const GUID IID_IDirectInput8A = {0xBF798030, 0x483A, 0x4DA2, {0xAA, 0x99, 0x5D, 0x64, 0xED, 0x36, 0x97, 0x00}};
const GUID GUID_SysMouse = {0x6F1D2B60, 0xD5A0, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
// DIDF_RELAXIS (2) and DIDF_ABSAXIS (1); the objects' lists aren't needed: each device knows its own state's layout
const DIDATAFORMAT c_dfDIMouse2 = {sizeof(DIDATAFORMAT), 16, 2, sizeof(DIMOUSESTATE2), 0, NULL};
const DIDATAFORMAT c_dfDIJoystick2 = {sizeof(DIDATAFORMAT), 16, 1, sizeof(DIJOYSTATE2), 0, NULL};
}
// the property ids (prerelease/dinput.h: objects of their own, where DirectInput casts 4, 5 and 24 to a GUID reference;
// only their addresses are compared)
const GUID PortDIPropRange = {4, 0, 0, {0}};
const GUID PortDIPropDeadZone = {5, 0, 0, {0}};
const GUID PortDIPropVidPid = {24, 0, 0, {0}};

namespace {

const HRESULT DIERR_GENERIC = E_FAIL;
// the port's instance GUIDs for the pads: "PADS", then the pad's number in the last enumeration
const DWORD PAD_GUID_SIGNATURE = 0x50414453;

bool trace() { return getenv("GTASA_PORT_TRACE") != NULL; }

class Device : public IDirectInputDevice8A
{
public:
    Device() : references(1), acquired(false), cooperativeFlags(DISCL_NONEXCLUSIVE | DISCL_FOREGROUND) {}
    virtual ~Device() {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **object)
    {
        *object = NULL;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() { return ++references; }
    ULONG STDMETHODCALLTYPE Release()
    {
        ULONG left = --references;
        if (!left) {
            Unacquire();
            delete this;
        }
        return left;
    }
    HRESULT STDMETHODCALLTYPE SetDataFormat(LPCDIDATAFORMAT format) { return format ? DI_OK : DIERR_INVALIDPARAM; }
    HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND, DWORD flags)
    {
        cooperativeFlags = flags;
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE Unacquire()
    {
        if (!acquired)
            return DI_NOEFFECT;
        acquired = false;
        Released();
        return DI_OK;
    }

protected:
    // what letting the device go does besides (the exclusive mouse's cursor)
    virtual void Released() {}

    ULONG references;
    bool acquired;
    DWORD cooperativeFlags;
};

// ---- the system mouse ----

class MouseDevice : public Device
{
public:
    HRESULT STDMETHODCALLTYPE GetCapabilities(LPDIDEVCAPS caps)
    {
        // a wheel mouse with five buttons, as a Windows one reports itself (X, Y and the wheel)
        caps->dwFlags = 1;  // DIDC_ATTACHED
        caps->dwDevType = 0x12;  // DI8DEVTYPE_MOUSE
        caps->dwAxes = 3;
        caps->dwButtons = 5;
        caps->dwPOVs = 0;
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE GetProperty(REFGUID, LPDIPROPHEADER) { return DIERR_UNSUPPORTED; }
    HRESULT STDMETHODCALLTYPE SetProperty(REFGUID, LPCDIPROPHEADER) { return DIERR_UNSUPPORTED; }
    HRESULT STDMETHODCALLTYPE GetObjectInfo(LPDIDEVICEOBJECTINSTANCEA, DWORD, DWORD) { return DIERR_OBJECTNOTFOUND; }
    HRESULT STDMETHODCALLTYPE Poll() { return acquired ? DI_NOEFFECT : DIERR_NOTACQUIRED; }
    HRESULT STDMETHODCALLTYPE Acquire()
    {
        if (acquired)
            return DI_NOEFFECT;
        acquired = true;
#if !defined(__ANDROID__)
        exclusive = (cooperativeFlags & DISCL_EXCLUSIVE) != 0;
        if (exclusive)
            PortWindowSetRelativeMouse(true);
#endif
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE GetDeviceState(DWORD size, LPVOID data)
    {
        if (!acquired)
            return DIERR_NOTACQUIRED;
        PortMouseState mouse;
        PortWindowGetMouseState(&mouse);
        DIMOUSESTATE2 state;
        memset(&state, 0, sizeof(state));
        state.lX = mouse.dx;
        state.lY = mouse.dy;
        state.lZ = mouse.wheel;
        memcpy(state.rgbButtons, mouse.buttons, sizeof(state.rgbButtons));
        memcpy(data, &state, size < sizeof(state) ? size : sizeof(state));
        return DI_OK;
    }

#if !defined(__ANDROID__)
protected:
    void Released()
    {
        if (exclusive)
            PortWindowSetRelativeMouse(false);
        exclusive = false;
    }

private:
    bool exclusive;
#endif
};

// ---- a game controller ----

class PadDevice : public Device
{
public:
    PadDevice(int pad, const PortPadInfo &info) : pad(pad), info(info)
    {
        for (int i = 0; i < PORT_PAD_AXES; i++) {
            rangeMin[i] = 0;
            rangeMax[i] = 65535;
        }
    }

    HRESULT STDMETHODCALLTYPE GetCapabilities(LPDIDEVCAPS caps)
    {
        int axes = 0;
        for (int i = 0; i < PORT_PAD_AXES; i++)
            if (info.axes & (1u << i))
                axes++;
        caps->dwFlags = 1;  // DIDC_ATTACHED
        caps->dwDevType = DI8DEVTYPE_GAMEPAD;
        caps->dwAxes = axes;
        caps->dwButtons = info.buttons;
        caps->dwPOVs = info.povs;
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE GetProperty(REFGUID property, LPDIPROPHEADER header)
    {
        if (&property == &DIPROP_VIDPID && header->dwSize >= sizeof(DIPROPDWORD)) {
            ((DIPROPDWORD *)header)->dwData = (DWORD)info.vendor | (DWORD)info.product << 16;
            return DI_OK;
        }
        if (&property == &DIPROP_RANGE && header->dwSize >= sizeof(DIPROPRANGE)) {
            int axis = AxisOf(header);
            if (axis < 0)
                return DIERR_OBJECTNOTFOUND;
            ((DIPROPRANGE *)header)->lMin = rangeMin[axis];
            ((DIPROPRANGE *)header)->lMax = rangeMax[axis];
            return DI_OK;
        }
        return DIERR_UNSUPPORTED;
    }
    HRESULT STDMETHODCALLTYPE SetProperty(REFGUID property, LPCDIPROPHEADER header)
    {
        if (&property != &DIPROP_RANGE || header->dwSize < sizeof(DIPROPRANGE))
            return DIERR_UNSUPPORTED;
        const DIPROPRANGE *range = (const DIPROPRANGE *)header;
        if (range->lMin >= range->lMax)
            return DIERR_INVALIDPARAM;
        for (int i = 0; i < PORT_PAD_AXES; i++) {
            if (header->dwHow == DIPH_DEVICE || i == AxisOf(header)) {
                rangeMin[i] = range->lMin;
                rangeMax[i] = range->lMax;
            }
        }
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE GetObjectInfo(LPDIDEVICEOBJECTINSTANCEA instance, DWORD object, DWORD how)
    {
        if (how != DIPH_BYOFFSET)
            return DIERR_UNSUPPORTED;
        bool found = false;
        if (object < (DWORD)DIJOFS_POV(0))
            found = object % 4 == 0 && (info.axes & (1u << (object / 4)));
        else if (object < (DWORD)DIJOFS_BUTTON(0))
            found = object % 4 == 0 && (int)(object - DIJOFS_POV(0)) / 4 < info.povs;
        else
            found = (int)(object - DIJOFS_BUTTON(0)) < info.buttons;
        if (!found)
            return DIERR_OBJECTNOTFOUND;
        DWORD size = instance->dwSize;
        memset(instance, 0, size);
        instance->dwSize = size;
        instance->dwOfs = object;
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE Acquire()
    {
        PortPadState state;
        if (!PortPadGetState(pad, &state))
            return DIERR_GENERIC;  // unplugged
        if (acquired)
            return DI_NOEFFECT;
        acquired = true;
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE Poll()
    {
        if (!acquired)
            return DIERR_NOTACQUIRED;
        PortPadState state;
        if (!PortPadGetState(pad, &state)) {
            acquired = false;
            return DIERR_INPUTLOST;
        }
        return DI_OK;
    }
    HRESULT STDMETHODCALLTYPE GetDeviceState(DWORD size, LPVOID data)
    {
        if (!acquired)
            return DIERR_NOTACQUIRED;
        PortPadState pad;
        if (!PortPadGetState(this->pad, &pad)) {
            acquired = false;
            return DIERR_INPUTLOST;
        }
        DIJOYSTATE2 state;
        memset(&state, 0, sizeof(state));
        LONG *axes = &state.lX;  // lX to lRz, then the two sliders: DIJOYSTATE2's first eight LONGs
        for (int i = 0; i < PORT_PAD_AXES; i++) {
            if (info.axes & (1u << i)) {
                long long span = (long long)rangeMax[i] - rangeMin[i];
                axes[i] = (LONG)(rangeMin[i] + ((long long)pad.axes[i] + 32768) * span / 65535);
            }
        }
        for (int i = 0; i < 4; i++)
            state.rgdwPOV[i] = 0xffffffffu;
        if (info.povs)
            state.rgdwPOV[0] = pad.pov;
        memcpy(state.rgbButtons, pad.buttons, PORT_PAD_BUTTONS);
        memcpy(data, &state, size < sizeof(state) ? size : sizeof(state));
        return DI_OK;
    }

private:
    // the axis a by-offset header names, or -1
    int AxisOf(LPCDIPROPHEADER header) const
    {
        if (header->dwHow != DIPH_BYOFFSET || header->dwObj % 4 || header->dwObj >= (DWORD)DIJOFS_POV(0))
            return -1;
        int axis = header->dwObj / 4;
        return (info.axes & (1u << axis)) ? axis : -1;
    }

    int pad;
    PortPadInfo info;
    LONG rangeMin[PORT_PAD_AXES], rangeMax[PORT_PAD_AXES];
};

// ---- the DirectInput object ----

class DirectInput : public IDirectInput8A
{
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **object)
    {
        *object = NULL;
        return E_NOINTERFACE;
    }
    // one for the process, as osw.cpp keeps one in PsGlobal
    ULONG STDMETHODCALLTYPE AddRef() { return 1; }
    ULONG STDMETHODCALLTYPE Release() { return 0; }

    HRESULT STDMETHODCALLTYPE CreateDevice(REFGUID instance, LPDIRECTINPUTDEVICE8A *device, IUnknown *)
    {
        *device = NULL;
        if (instance == GUID_SysMouse) {
            *device = new MouseDevice;
            return DI_OK;
        }
        PortPadInfo info;
        if (instance.Data1 == PAD_GUID_SIGNATURE && PortPadGetInfo(instance.Data2, &info)) {
            *device = new PadDevice(instance.Data2, info);
            return DI_OK;
        }
        return DIERR_DEVICENOTREG;
    }

    HRESULT STDMETHODCALLTYPE EnumDevices(DWORD devType, LPDIENUMDEVICESCALLBACKA callback, LPVOID context, DWORD)
    {
        // the pads (the window layer's are all attached); the mouse and keyboard aren't asked for
        if (devType != DI8DEVCLASS_GAMECTRL && devType != DI8DEVCLASS_ALL)
            return DI_OK;
        int count = PortPadEnumerate();
        for (int i = 0; i < count; i++) {
            PortPadInfo info;
            if (!PortPadGetInfo(i, &info))
                continue;
            DIDEVICEINSTANCEA instance;
            memset(&instance, 0, sizeof(instance));
            instance.dwSize = sizeof(instance);
            instance.guidInstance.Data1 = PAD_GUID_SIGNATURE;
            instance.guidInstance.Data2 = (WORD)i;
            instance.guidProduct.Data1 = (DWORD)info.vendor | (DWORD)info.product << 16;
            instance.dwDevType = DI8DEVTYPE_GAMEPAD;
            snprintf(instance.tszInstanceName, sizeof(instance.tszInstanceName), "%s", info.name);
            snprintf(instance.tszProductName, sizeof(instance.tszProductName), "%s", info.name);
            if (trace())
                fprintf(stderr, "DirectInput: pad %d: %s, %d buttons, axes %#x, %d POV\n", i, info.name, info.buttons,
                        info.axes, info.povs);
            if (callback(&instance, context) == DIENUM_STOP)
                break;
        }
        return DI_OK;
    }
};

DirectInput directInput;

}  // namespace

extern "C" HRESULT WINAPI DirectInput8Create(HINSTANCE, DWORD, REFIID, LPVOID *out, IUnknown *)
{
    *out = &directInput;
    return DI_OK;
}
