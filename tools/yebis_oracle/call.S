# oracle_call(fn, args, n, xmm0_out) -> rax
#
# Calls fn with n (>= 0) 64-bit arguments by the Microsoft x64 convention,
# whatever their types: argument i < 4 goes into both its integer register
# (rcx, rdx, r8, r9) and its xmm register (xmm0..3), so an int and a float
# argument alike land where the callee reads them (a float in the low 32
# bits). Arguments 4.. go on the stack above the 32-byte home area. `args`
# must hold at least 4 entries. The callee's xmm0 is stored to *xmm0_out.

    .intel_syntax noprefix
    .text
    .globl oracle_call
oracle_call:
    push rbp
    mov rbp, rsp
    push rbx
    push rsi
    push rdi
    push r12
    mov r10, rcx            # fn
    mov rsi, rdx            # args
    mov ebx, r8d            # n
    mov r12, r9             # xmm0_out
    mov eax, ebx
    sub eax, 4
    jg 1f
    xor eax, eax
1:  lea rcx, [rax*8 + 32 + 15]
    and rcx, -16
    sub rsp, rcx            # rsp stays 16-aligned (entry 8 + 5 pushes)
    xor edi, edi
2:  cmp edi, eax
    jge 3f
    mov rdx, [rsi + rdi*8 + 32]
    mov [rsp + rdi*8 + 32], rdx
    inc edi
    jmp 2b
3:  mov rcx, [rsi]
    mov rdx, [rsi + 8]
    mov r8, [rsi + 16]
    mov r9, [rsi + 24]
    movq xmm0, rcx
    movq xmm1, rdx
    movq xmm2, r8
    movq xmm3, r9
    call r10
    movq [r12], xmm0
    lea rsp, [rbp - 32]
    pop r12
    pop rdi
    pop rsi
    pop rbx
    pop rbp
    ret
