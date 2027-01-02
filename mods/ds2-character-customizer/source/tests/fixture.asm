; Invoke the real entity relay with the same Win64 register layout as DS2.
; RCX relay, RDX dummy manager, R8D slot, R9 dummy component, stack: visible, tag.
.code
invokeEntity PROC FRAME
    push rbx
    .pushreg rbx
    push rsi
    .pushreg rsi
    sub rsp, 28h
    .allocstack 28h
    .endprolog
    mov rax, rcx
    mov rbx, rdx
    mov esi, r8d
    mov rcx, r9
    movzx edx, byte ptr [rsp+60h]
    mov r8, [rsp+68h]
    call rax
    add rsp, 28h
    pop rsi
    pop rbx
    ret
invokeEntity ENDP
invokeMenuSlot PROC FRAME
    push r13
    .pushreg r13
    push rdi
    .pushreg rdi
    sub rsp, 28h
    .allocstack 28h
    .endprolog
    mov rax, rcx
    mov r13, rdx
    mov edi, r8d
    mov rcx, r9
    movzx edx, byte ptr [rsp+60h]
    mov r8, [rsp+68h]
    call rax
    add rsp, 28h
    pop rdi
    pop r13
    ret
invokeMenuSlot ENDP
; Simulate only the register contract at the jump, with a local continuation.
EXTERN suitReturn:QWORD
invokeSuit PROC FRAME
    push rsi
    .pushreg rsi
    push rdi
    .pushreg rdi
    sub rsp, 38h
    .allocstack 38h
    .endprolog
    mov rax, [suitReturn]
    mov [rsp+20h], rax
    lea rax, finished
    mov [suitReturn], rax
    mov rsi, rdx
    mov rdi, r8
    jmp rcx
finished:
    mov rdx, [rsp+20h]
    mov [suitReturn], rdx
    mov rax, rdi
    add rsp, 38h
    pop rdi
    pop rsi
    ret
invokeSuit ENDP

; Both destinations are local. Verify the Suit type in EDX on refresh.
EXTERN equalReturn:QWORD
EXTERN refreshReturn:QWORD
invokeIdle PROC FRAME
    push rsi
    .pushreg rsi
    sub rsp, 30h
    .allocstack 30h
    .endprolog
    mov rax, [equalReturn]
    mov [rsp+20h], rax
    mov rax, [refreshReturn]
    mov [rsp+28h], rax
    lea rax, skipped
    mov [equalReturn], rax
    lea rax, issued
    mov [refreshReturn], rax
    mov rsi, rdx
    mov edx, r8d
    jmp rcx
issued:
    mov eax, 1
    test edx, edx
    jz complete
    mov eax, 2
    jmp complete
skipped:
    xor eax, eax
complete:
    mov rdx, [rsp+20h]
    mov [equalReturn], rdx
    mov rdx, [rsp+28h]
    mov [refreshReturn], rdx
    add rsp, 30h
    pop rsi
    ret
invokeIdle ENDP

invokeWait PROC FRAME
    push rsi
    .pushreg rsi
    sub rsp,30h
    .allocstack 30h
    .endprolog
    mov rsi,rdx
    movss dword ptr [rsp+20h],xmm2
    movaps xmm0,xmm2
    call rcx
    seta al
    movzx eax,al
    comiss xmm0,dword ptr [rsp+20h]
    je preserved
    mov eax,2
preserved:
    add rsp,30h
    pop rsi
    ret
invokeWait ENDP

; Simulate both original arguments at the secondary art call and observe
; RDI at the point where the native caller uses the camo subobject.
invokeScene PROC FRAME
    push rsi
    .pushreg rsi
    push rdi
    .pushreg rdi
    sub rsp,28h
    .allocstack 28h
    .endprolog
    mov rax,rcx
    mov rsi,rdx
    mov rcx,r8
    mov rdx,r9
    mov rdi,[rsp+60h]
    call rax
    mov rax,rdi
    add rsp,28h
    pop rdi
    pop rsi
    ret
invokeScene ENDP

; Camera update saves the component in RSI across a regular lookup call.
invokeCamera PROC FRAME
    push rsi
    .pushreg rsi
    sub rsp,20h
    .allocstack 20h
    .endprolog
    mov rsi,rdx
    call rcx
    add rsp,20h
    pop rsi
    ret
invokeCamera ENDP
END
