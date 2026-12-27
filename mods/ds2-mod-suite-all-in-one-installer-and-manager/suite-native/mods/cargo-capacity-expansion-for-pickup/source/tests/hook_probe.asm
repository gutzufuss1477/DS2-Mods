; Execute emitted hook bytes against synthetic objects, never against the game.
option casemap:none
.code
RunHook PROC FRAME
    push rbp
    .pushreg rbp
    push rbx
    .pushreg rbx
    push rsi
    .pushreg rsi
    push rdi
    .pushreg rdi
    push r12
    .pushreg r12
    push r13
    .pushreg r13
    push r14
    .pushreg r14
    push r15
    .pushreg r15
    sub rsp,38h
    .allocstack 38h
    .endprolog
    mov rbp,rcx
    mov [rsp+28h],rdx
    push qword ptr [rbp+70h]
    popfq
    mov rax,[rbp+00h]
    mov rcx,[rbp+08h]
    mov rdx,[rbp+10h]
    mov rbx,[rbp+18h]
    mov rsi,[rbp+20h]
    mov rdi,[rbp+28h]
    mov r8,[rbp+30h]
    mov r9,[rbp+38h]
    mov r10,[rbp+40h]
    mov r11,[rbp+48h]
    mov r12,[rbp+50h]
    mov r13,[rbp+58h]
    mov r14,[rbp+60h]
    mov r15,[rbp+68h]
    mov [rbp+78h],rsp
    call qword ptr [rsp+28h]
    mov [rbp+80h],rsp
    mov [rbp+00h],rax
    mov [rbp+08h],rcx
    mov [rbp+10h],rdx
    mov [rbp+18h],rbx
    mov [rbp+20h],rsi
    mov [rbp+28h],rdi
    mov [rbp+30h],r8
    mov [rbp+38h],r9
    mov [rbp+40h],r10
    mov [rbp+48h],r11
    mov [rbp+50h],r12
    mov [rbp+58h],r13
    mov [rbp+60h],r14
    mov [rbp+68h],r15
    pushfq
    pop qword ptr [rbp+70h]
    add rsp,38h
    pop r15
    pop r14
    pop r13
    pop r12
    pop rdi
    pop rsi
    pop rbx
    pop rbp
    ret
RunHook ENDP
END
