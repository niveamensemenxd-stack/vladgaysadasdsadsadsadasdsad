.code

Luck_ReadVirtualMemory PROC
    mov r10, rcx
    mov eax, 63     ; nt!ZwReadVirtualMemory
    syscall
    ret
Luck_ReadVirtualMemory ENDP

Luck_WriteVirtualMemory PROC
    mov r10, rcx
    mov eax, 58     ; nt!ZwWriteVirtualMemory
    syscall
    ret
Luck_WriteVirtualMemory ENDP

END