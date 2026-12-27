; Original synthetic routines for a non-shipping x86 test host. Layout only,
; no game code. The first PE section starts at 00401000h.
.686
.model flat, C
.code
fixture_start LABEL BYTE
PUBLIC fixture_start

at_slot MACRO location
    ORG location - 401000h
ENDM

at_slot 46A036h
    call fake_conversion
    ret
at_slot 53D7FDh
    call fake_camera
    ret
at_slot 53EB6Eh
    call fake_camera
    ret
at_slot 53F413h
    push dword ptr [esp+4]
    call fake_mouse
    add esp, 4
    ret
at_slot 561902h
    call fake_conversion
    ret
at_slot 56191Ah
    call fake_conversion
    ret
at_slot 561A80h
fake_elapsed:
    mov eax, 123456789
    ret
at_slot 561C32h
    call fake_conversion
    ret
at_slot 619450h
fake_camera:
    mov eax, 43
    ret
at_slot 619B60h
fake_idle:
    mov eax, 71
    ret
at_slot 746ED0h
fake_mouse:
    mov eax, 99
    ret
at_slot 748D1Fh
    call fake_elapsed
    ret
at_slot 748D9Bh
    call fake_idle
    ret
at_slot 821B40h
fake_conversion:
    fstp st(0)
    mov eax, 17
    ret
at_slot 0C17054h
    dd 0
at_slot 0C97C28h
    dd 0
END
