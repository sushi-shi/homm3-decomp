; homm3.analysis.od_colors - the code added to VC5's c2.exe (11.00) to log
; its global register colouring. Assembled into od_colors.CAVE:
;
;     nasm -f bin -o cave.bin scripts/homm3/analysis/od_colors.asm
;
; It is loaded as a new section `.trace` at 0x4a3000 (read, write, execute)
; and entered from three patched sites through the jump table at its start.
; Records are appended to the file named by HOMM3_VC5_TRACE with the C
; runtime c2.exe already imports (getenv, atoi, fopen, fwrite, fclose).
;
;   "FUNC" + decision count so far                    one per allocation pass
;   "POPG" + group address + group[0x50] + eligible[9]     a group the driver
;                                                          takes off its list
;   "COLR" + class + chosen + group address + group[0x50]
;          + cost[9] + eligible[9]                    a group given a register
;
; HOMM3_VC5_FORCE=N with HOMM3_VC5_FORCE_REG=R replaces the register chosen
; at decision N (counted from 1 over the whole compile) with register R.
bits 32
org 0x4a3000
%define IAT_fopen   0x48d0c0
%define IAT_fwrite  0x48d04c
%define IAT_fclose  0x48d0ac
%define IAT_getenv  0x48d0a4
%define IAT_atoi    0x48d0e4
%define SET_TEST    0x40181e    ; __fastcall(set, register): is it a member
%define COST        0x4931d8    ; the nine-dword cost array
%define COLOR_BACK  0x41b902
%define FUNC_BACK   0x42a918
%define POP_BACK    0x417202

    jmp near color_hook             ; +0
    jmp near func_hook              ; +5
    jmp near pop_hook               ; +10

pop_hook:                           ; from 0x4171fd: mov esi,ecx / mov ecx,[ebp]
    mov esi, ecx
    mov ecx, [ebp]
    pushfd
    pushad
    call init
    mov dword [rec], 0x47504f50     ; "POPG"
    mov [rec+4], esi
    mov [group], esi
    mov ecx, 0x14
    mov edi, rec+8
    rep movsd
    mov ebx, rec+8+0x50
    call eligible
    mov eax, 8+0x50+36
    call write_rec
    popad
    popfd
    push POP_BACK
    ret

color_hook:                         ; from 0x41b8fb: mov esi,[esp+10h] / lea edx,[edi+edi*4]
    mov esi, [esp+0x10]
    pushfd
    pushad
    call init
    inc dword [counter]
    mov eax, [counter]
    cmp eax, [force_n]
    jne .keep
    mov eax, [force_r]
    mov [esp], eax                  ; the saved edi: the chosen register
    mov edi, eax
.keep:
    mov dword [rec], 0x524c4f43     ; "COLR"
    mov [rec+4], ebx                ; the register class
    mov [rec+8], edi
    mov [rec+12], esi
    mov [group], esi
    mov ecx, 0x14
    mov edi, rec+16
    rep movsd
    mov esi, COST
    mov ecx, 9
    rep movsd
    mov ebx, rec+16+0x50+36
    call eligible
    mov eax, 16+0x50+36+36
    call write_rec
    popad
    popfd
    lea edx, [edi+edi*4]
    push COLOR_BACK
    ret

func_hook:                          ; from 0x42a90e: the rotation cursor's reset
    mov dword [0x491120], 0x491100
    pushfd
    pushad
    call init
    mov dword [rec], 0x434e5546     ; "FUNC"
    mov eax, [counter]
    mov [rec+4], eax
    mov eax, 8
    call write_rec
    popad
    popfd
    push FUNC_BACK
    ret

eligible:                           ; ebx -> nine dwords: [group]'s candidate set
    mov dword [index], 0
.next:
    mov esi, [group]
    mov ecx, [esi+0x20]
    xor eax, eax
    test ecx, ecx
    je .store
    mov edx, [index]
    mov eax, SET_TEST
    call eax
.store:
    mov edx, [index]
    mov [ebx+edx*4], eax
    inc edx
    mov [index], edx
    cmp edx, 9
    jb .next
    ret

init:
    cmp dword [ready], 0
    jne .done
    mov dword [ready], 1
    push env_log
    call [IAT_getenv]
    add esp, 4
    mov [path], eax
    push env_force
    call [IAT_getenv]
    add esp, 4
    test eax, eax
    je .done
    push eax
    call [IAT_atoi]
    add esp, 4
    mov [force_n], eax
    push env_reg
    call [IAT_getenv]
    add esp, 4
    test eax, eax
    je .done
    push eax
    call [IAT_atoi]
    add esp, 4
    mov [force_r], eax
.done:
    ret

write_rec:                          ; eax = the record's length
    mov [length], eax
    mov eax, [path]
    test eax, eax
    je .out
    push mode
    push eax
    call [IAT_fopen]
    add esp, 8
    test eax, eax
    je .out
    mov [file], eax
    push eax
    push dword [length]
    push 1
    push rec
    call [IAT_fwrite]
    add esp, 16
    push dword [file]
    call [IAT_fclose]
    add esp, 4
.out:
    ret

env_log:   db "HOMM3_VC5_TRACE", 0
env_force: db "HOMM3_VC5_FORCE", 0
env_reg:   db "HOMM3_VC5_FORCE_REG", 0
mode:      db "ab", 0
align 4
ready:   dd 0
path:    dd 0
force_n: dd -1
force_r: dd 0
counter: dd 0
index:   dd 0
group:   dd 0
length:  dd 0
file:    dd 0
rec:
