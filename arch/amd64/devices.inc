; Boot samples for /dev/entropy and a separate seed for the XRP stream.
DEV_POOL_BYTES  equ 256
DEV_READ_MAX    equ 65536
DEV_NULL        equ 1
DEV_ZERO        equ 2
DEV_ENTROPY     equ 3
DEV_PRNG        equ 4

dev_rng_init:
        push rbx
        xor eax, eax
        cpuid
        mov r8d, eax
        cmp r8d, 1
        jb .collect
        mov eax, 1
        cpuid
        bt ecx, 30
        setc byte [dev_has_rdrand]
        cmp r8d, 7
        jb .collect
        mov eax, 7
        xor ecx, ecx
        cpuid
        bt ebx, 18
        setc byte [dev_has_rdseed]
.collect:
        call rtc_epoch
        rol rax, 23
        mov r8, rax
        call dev_boot_sample
        push rax                       ; first sample seeds the generator
        mov edi, dev_entropy
        mov ecx, DEV_POOL_BYTES / 8
.next:
        call dev_boot_sample
        stosq
        loop .next
        mov dword [dev_entropy_left], DEV_POOL_BYTES
        pop rsi
        mov edi, 1
        call dev_prng_call
        pop rbx
        ret

; A hardware sample, or a mix of RTC, TSC and PIT timing on older CPUs.
; r8 holds the boot RTC contribution. Keeps rdi and rcx for the fill loop.
dev_boot_sample:
        call dev_hw_qword
        jc .out
        xor eax, eax
        out 0x43, al                   ; latch PIT channel 0
        in al, 0x40
        movzx r9d, al
        in al, 0x40
        movzx eax, al
        shl eax, 8
        or r9d, eax
        shl r9, 48
        rdtsc
        shl rdx, 32
        or rax, rdx
        xor rax, r9
        xor rax, r8
.out:
        ret

; CF set on success. Never execute an instruction the CPU did not advertise.
dev_hw_qword:
        cmp byte [dev_has_rdseed], 0
        je .rdrand
        mov r9d, 32
.seed_try:
        rdseed rax
        jc .out
        pause
        dec r9d
        jnz .seed_try
.rdrand:
        cmp byte [dev_has_rdrand], 0
        je .failed
        mov r9d, 10
.rand_try:
        rdrand rax
        jc .out
        pause
        dec r9d
        jnz .rand_try
.failed:
        clc
.out:
        ret

; Call the freestanding build of src/prng64_xrp32.c using the SysV ABI.
dev_prng_call:
        push rbp
        mov rbp, rsp
        and rsp, -16
        call dev_prng_entry
        mov rsp, rbp
        pop rbp
        ret

; rdi/rcx is the destination. Keep unused bytes for the next read.
dev_prng_generate:
        push r12
        push r13
        mov r12, rdi
        mov r13, rcx
.next:
        cmp byte [dev_prng_left], 0
        jne .take
        xor edi, edi
        xor esi, esi
        call dev_prng_call
        mov [dev_prng_word], rax
        mov byte [dev_prng_left], 8
.take:
        mov rax, [dev_prng_word]
        mov [r12], al
        shr rax, 8
        mov [dev_prng_word], rax
        dec byte [dev_prng_left]
        inc r12
        dec r13
        jnz .next
        pop r13
        pop r12
        ret

; k_dev_read(s): device count -> counted binary string, including NULs.
; Null means a bad request.
bi_k_dev_read:
        cmp esi, 2
        jne .bad
        cmp qword [rdi], T_INT
        jne .bad
        cmp qword [rdi + 16], T_INT
        jne .bad
        mov rax, [rdi + 8]
        sub rax, DEV_NULL
        cmp rax, DEV_PRNG - DEV_NULL
        ja .bad
        mov rcx, [rdi + 24]
        test rcx, rcx
        js .bad
        mov eax, DEV_READ_MAX
        cmp rcx, rax
        cmova rcx, rax
        push rdx
        push r12
        push r13
        mov r12, [rdi + 8]
        cmp r12d, DEV_NULL
        jne .entropy
        xor ecx, ecx
.entropy:
        cmp r12d, DEV_ENTROPY
        jne .alloc
        mov eax, [dev_entropy_left]
        cmp rcx, rax
        cmova rcx, rax
.alloc:
        push rcx
        lea rdi, [rcx + STR_BYTES + 1]
        call alloc                     ; also supplies the zeros for /dev/zero
        pop rcx
        mov r13, rax
        mov [rax + STR_LEN], rcx
        test rcx, rcx
        jz .done
        lea rdi, [rax + STR_BYTES]
        cmp r12d, DEV_ENTROPY
        jne .generate
        ; All opens consume the same FIFO.
        mov esi, DEV_POOL_BYTES
        sub esi, [dev_entropy_left]
        sub [dev_entropy_left], ecx
        add rsi, dev_entropy
        mov r8, rsi
        mov r9, rcx
        rep movsb
        xor eax, eax
        mov rdi, r8
        mov rcx, r9
        rep stosb
        jmp .done
.generate:
        cmp r12d, DEV_PRNG
        jne .done
        call dev_prng_generate
.done:
        mov rax, r13
        pop r13
        pop r12
        pop rdx
        jmp bi_str_out
.bad:
        jmp n_bi_null

n_k_dev_read:   db "k_dev_read", 0
