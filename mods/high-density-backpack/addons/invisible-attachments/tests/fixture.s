.intel_syntax noprefix
.text
# Test the actual native prologue/common epilogue with the installed relay.
# The synthetic body skips gameplay and reaches the original epilogue unchanged.
.globl invoke_native_fixture
.seh_proc invoke_native_fixture
invoke_native_fixture:
    sub rsp,0x38
    .seh_stackalloc 0x38
    .seh_endprologue
    mov [rsp+0x20],rcx
    mov rcx,rdx
    call qword ptr [rsp+0x20]
    # cookie_stub returns this value; postprocessing must preserve native output.
    mov rdx,0x123456789ABCDEF0
    cmp rax,rdx
    jne .Lbad
    movq rax,xmm0
    mov rdx,0x1020304050607080
    cmp rax,rdx
    jne .Lbad
    xor eax,eax
    add rsp,0x38
    ret
.Lbad:
    mov eax,1
    add rsp,0x38
    ret
.seh_endproc

.globl cookie_stub
cookie_stub:
    inc dword ptr [rip+cookie_calls]
    cmp rcx,qword ptr [rip+expected_cookie]
    je .Lcookie_ok
    inc dword ptr [rip+cookie_errors]
.Lcookie_ok:
    mov rax,rsp
    and eax,15
    cmp eax,8
    je .Lalign_ok
    inc dword ptr [rip+cookie_errors]
.Lalign_ok:
    mov rax,0x1020304050607080
    movq xmm0,rax
    mov rax,0x123456789ABCDEF0
    ret
