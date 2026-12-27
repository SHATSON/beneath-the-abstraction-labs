/* memmap.c - a UEFI application that prints the firmware's memory map. */
#include <efi.h>
#include <efilib.h>

static const CHAR16 *type_name(UINT32 t)
{
    static const CHAR16 *names[] = {
        L"Reserved", L"LoaderCode", L"LoaderData", L"BootServicesCode",
        L"BootServicesData", L"RuntimeServicesCode", L"RuntimeServicesData",
        L"Conventional", L"Unusable", L"ACPIReclaim", L"ACPINVS", L"MMIO",
        L"MMIOPortSpace", L"PalCode", L"Persistent",
    };
    return t < sizeof names / sizeof names[0] ? names[t] : L"(other)";
}

EFI_STATUS EFIAPI efi_main(EFI_HANDLE image, EFI_SYSTEM_TABLE *st)
{
    InitializeLib(image, st);
    Print(L"Firmware: %s, revision %d.%d, UEFI %d.%d\n", st->FirmwareVendor,
          st->FirmwareRevision >> 16, st->FirmwareRevision & 0xffff,
          st->Hdr.Revision >> 16, (st->Hdr.Revision & 0xffff) / 10);

    UINTN size = 0, key, desc_size;
    UINT32 desc_version;
    EFI_MEMORY_DESCRIPTOR *map = NULL;
    /* First call with size 0: the firmware tells us how big the buffer must be. */
    EFI_STATUS s = uefi_call_wrapper(BS->GetMemoryMap, 5, &size, map, &key, &desc_size, &desc_version);
    size += 2 * desc_size;              /* allocating the buffer can add entries */
    uefi_call_wrapper(BS->AllocatePool, 3, EfiLoaderData, size, (void **)&map);
    s = uefi_call_wrapper(BS->GetMemoryMap, 5, &size, map, &key, &desc_size, &desc_version);
    if (EFI_ERROR(s)) { Print(L"GetMemoryMap: %r\n", s); return s; }

    UINTN n = size / desc_size;
    UINT64 pages[16] = {0};
    Print(L"%d descriptors of %d bytes (sizeof struct = %d), map key %d\n",
          n, desc_size, sizeof(EFI_MEMORY_DESCRIPTOR), key);
    Print(L"  #  Type                 Physical start      Pages      Attributes\n");
    for (UINTN i = 0; i < n; i++) {
        /* Step by desc_size, not by sizeof: the firmware may use a larger descriptor. */
        EFI_MEMORY_DESCRIPTOR *d = (EFI_MEMORY_DESCRIPTOR *)((UINT8 *)map + i * desc_size);
        if (d->Type < 16) pages[d->Type] += d->NumberOfPages;
        if (i < 12 || i >= n - 4)
            Print(L"%3d  %-20s %016lx %8ld  %016lx\n", i, type_name(d->Type),
                  d->PhysicalStart, d->NumberOfPages, d->Attribute);
        else if (i == 12)
            Print(L"  ... (%d more) ...\n", n - 16);
    }
    Print(L"Totals (KiB):\n");
    for (UINT32 t = 0; t < 15; t++)
        if (pages[t]) Print(L"  %-20s %9ld\n", type_name(t), pages[t] * 4);
    uefi_call_wrapper(BS->FreePool, 1, map);

    uefi_call_wrapper(RT->ResetSystem, 4, EfiResetShutdown, EFI_SUCCESS, 0, NULL);
    return EFI_SUCCESS;
}
