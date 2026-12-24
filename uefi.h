#pragma once
#include <stdint.h>
#include <stddef.h>
#define FALSE 0

typedef uint64_t uintn_t;
typedef uintn_t efi_status_t;
#define EFI_SUCCESS 0
#define EFIAPI __attribute__((ms_abi))

typedef struct { uint32_t Data1; uint16_t Data2; uint16_t Data3; uint8_t Data4[8]; } efi_guid_t;
typedef struct { uint16_t ScanCode; uint16_t UnicodeChar; } efi_input_key_t;

#define SCAN_UP 0x01
#define SCAN_DOWN 0x02
#define SCAN_RIGHT 0x03
#define SCAN_LEFT 0x04
#define SCAN_ESC 0x17

typedef struct _efi_simple_text_input_protocol {
    void *Reset;
    efi_status_t (EFIAPI *ReadKeyStroke)(struct _efi_simple_text_input_protocol *This, efi_input_key_t *Key);
    void *WaitForKey;
} efi_simple_text_input_protocol_t;

#define EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID {0x9042a9de, 0x23dc, 0x4a38, {0x96, 0xfb, 0x7a, 0xde, 0xd0, 0x80, 0x51, 0x6a}}

typedef struct {
    uint32_t Version;
    uint32_t HorizontalResolution;
    uint32_t VerticalResolution;
    uint32_t PixelFormat;
    uint32_t PixelInformation[4];
    uint32_t PixelsPerScanLine;
} efi_gop_mode_info_t;

typedef struct {
    uint32_t MaxMode;
    uint32_t Mode;
    efi_gop_mode_info_t *Info;
    uintn_t SizeOfInfo;
    uint64_t FrameBufferBase;
    uintn_t FrameBufferSize;
} efi_gop_mode_t;

typedef struct _efi_gop {
    efi_status_t (EFIAPI *QueryMode)(struct _efi_gop *This, uint32_t ModeNumber, uintn_t *SizeOfInfo, efi_gop_mode_info_t **Info);
    efi_status_t (EFIAPI *SetMode)(struct _efi_gop *This, uint32_t ModeNumber);
    void *Blt;
    efi_gop_mode_t *Mode;
} efi_gop_t;

#define EFI_SIMPLE_POINTER_PROTOCOL_GUID {0x31878c87, 0xb75, 0x11d5, {0x9a, 0x4f, 0x0, 0x90, 0x27, 0x3f, 0xc1, 0x4d}}

typedef struct { int32_t RelativeMovementX; int32_t RelativeMovementY; int32_t RelativeMovementZ; uint8_t LeftButton; uint8_t RightButton; } efi_simple_pointer_state_t;
typedef struct { uint64_t ResolutionX; uint64_t ResolutionY; uint64_t ResolutionZ; uint8_t LeftButton; uint8_t RightButton; } efi_simple_pointer_mode_t;

typedef struct _efi_simple_pointer_protocol {
    efi_status_t (EFIAPI *Reset)(struct _efi_simple_pointer_protocol *This, uint8_t ExtendedVerification);
    efi_status_t (EFIAPI *GetState)(struct _efi_simple_pointer_protocol *This, efi_simple_pointer_state_t *State);
    void *WaitForInput;
    efi_simple_pointer_mode_t *Mode;
} efi_simple_pointer_protocol_t;

typedef struct {
    char _pad1[24];
    void *RaiseTPL, *RestoreTPL, *AllocatePages, *FreePages, *GetMemoryMap, *AllocatePool, *FreePool;
    void *CreateEvent, *SetTimer, *WaitForEvent, *SignalEvent, *CloseEvent, *CheckEvent;
    void *InstallProtocolInterface, *ReinstallProtocolInterface, *UninstallProtocolInterface, *HandleProtocol;
    void *Reserved, *RegisterProtocolNotify, *LocateHandle, *LocateDevicePath, *InstallConfigurationTable;
    void *LoadImage, *StartImage, *Exit, *UnloadImage, *ExitBootServices;
    void *GetNextMonotonicCount;
    efi_status_t (EFIAPI *Stall)(uintn_t Microseconds);
    efi_status_t (EFIAPI *SetWatchdogTimer)(uintn_t Timeout, uint64_t WatchdogCode, uintn_t DataSize, uint16_t *WatchdogData);
    void *ConnectController, *DisconnectController, *OpenProtocol, *CloseProtocol, *OpenProtocolInformation;
    void *ProtocolsPerHandle, *LocateHandleBuffer;
    efi_status_t (EFIAPI *LocateProtocol)(efi_guid_t *Protocol, void *Registration, void **Interface);
} efi_boot_services_t;

typedef struct {
    char _pad1[40];
    void *ConsoleInHandle;
    efi_simple_text_input_protocol_t *ConIn;
    void *ConsoleOutHandle, *ConOut, *StandardErrorHandle, *StdErr, *RuntimeServices;
    efi_boot_services_t *BootServices;
} efi_system_table_t;

static efi_system_table_t *ST;
static efi_boot_services_t *BS;
int main(int argc, char **argv);

efi_status_t EFIAPI efi_main(void *ImageHandle, efi_system_table_t *SystemTable) {
    ST = SystemTable;
    BS = SystemTable->BootServices;
    return main(0, NULL);
}
