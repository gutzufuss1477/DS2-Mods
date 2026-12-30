; Called by the final jump after the game's successful Body lookup.
; The surrounding function already has a Win64 call area and aligned RSP.
; Preserve its nonvolatile state except RDI, the selected unit. The next
; block loads ArtPartsData, then uses the same unit for camouflage.
EXTERN shouldRefresh:PROC
EXTERN equalReturn:QWORD
EXTERN refreshReturn:QWORD
EXTERN chooseBody:PROC
EXTERN suitReturn:QWORD
.code
suitRelay PROC
    mov rcx, rdi
    mov rdx, r9
    movzx r8d, byte ptr [rsi+6Ch]
    call chooseBody
    mov rdi, rax
    jmp qword ptr [suitReturn]
suitRelay ENDP

; Only reached for equal types with the streaming lock held. Both original
; continuations define flags and volatile registers before use except DL
; (the type for the resource search). The refresh path always uses Suit = 0.
equalRelay PROC
    test dl, dl
    jnz unchanged
    mov rcx, rsi
    call shouldRefresh
    test al, al
    jz unchanged
    xor edx, edx
    jmp qword ptr [refreshReturn]
unchanged:
    jmp qword ptr [equalReturn]
equalRelay ENDP

; Original CALL at e6227a. RDI already addresses the field unit's camouflage
; (+38h). Return the matching pair only for the dedicated menu actor.
EXTERN chooseSceneUnit:PROC
EXTERN sceneArtReturn:QWORD
sceneArtRelay PROC FRAME
    sub rsp,38h
    .allocstack 38h
    .endprolog
    mov [rsp+20h],rcx
    mov [rsp+28h],rdx
    mov r8,rdi
    mov r9,rsi
    call chooseSceneUnit
    mov rcx,[rsp+20h]
    mov rdx,[rsp+28h]
    test rax,rax
    jz bindScene
    lea rdi,[rax+38h]
    mov rdx,[rax+28h]
bindScene:
    add rsp,38h
    jmp qword ptr [sceneArtReturn]
sceneArtRelay ENDP
END
