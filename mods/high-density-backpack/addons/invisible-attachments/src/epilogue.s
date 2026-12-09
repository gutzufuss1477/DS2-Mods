.intel_syntax noprefix
.text
# Original B3DC22 CALL __security_check_cookie is retained inside this adapter.
# RDI is either the info pointer or info+5450 after the two-charm outline loop.
# Resolve it against live local contexts. RSP+70 is NOT usable here: native
# inventory helpers reuse that original argument spill as a temporary vector.
.globl backpack_visibility_epilogue
.seh_proc backpack_visibility_epilogue
backpack_visibility_epilogue:
    sub rsp, 0xD8
    .seh_stackalloc 0xD8
    .seh_endprologue
    call qword ptr [rip+g_original_cookie]
    mov [rsp+0x20], rax
    mov [rsp+0x28], rcx
    mov [rsp+0x30], rdx
    mov [rsp+0x38], r8
    mov [rsp+0x40], r9
    mov [rsp+0x48], r10
    mov [rsp+0x50], r11
    movdqu [rsp+0x60], xmm0
    movdqu [rsp+0x70], xmm1
    movdqu [rsp+0x80], xmm2
    movdqu [rsp+0x90], xmm3
    movdqu [rsp+0xA0], xmm4
    movdqu [rsp+0xB0], xmm5
    mov rcx, rdi
    call backpack_visibility_after_update
    movdqu xmm0, [rsp+0x60]
    movdqu xmm1, [rsp+0x70]
    movdqu xmm2, [rsp+0x80]
    movdqu xmm3, [rsp+0x90]
    movdqu xmm4, [rsp+0xA0]
    movdqu xmm5, [rsp+0xB0]
    mov rax, [rsp+0x20]
    mov rcx, [rsp+0x28]
    mov rdx, [rsp+0x30]
    mov r8, [rsp+0x38]
    mov r9, [rsp+0x40]
    mov r10, [rsp+0x48]
    mov r11, [rsp+0x50]
    add rsp, 0xD8
    ret
.seh_endproc
