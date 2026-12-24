/* crt_qnx.S - program start for QNX 6.5 x86, written from the observed behaviour of qcc-built binaries:
   _init_libc(argc, argv, envp, auxv, exitfunc), the (pre)init/fini array hooks, main, exit. */
        .section .note,"a"
        .long 4, 8, 3            /* name size, desc size, type 3 = stack note */
        .ascii "QNX\0"
        .long 0, 0x1000          /* stack size default, prealloc 4 KB (as qcc emits) */

        .text
        .globl _start
        .type _start,@function
_start:
        mov   %edx, %ebx                 /* exit function from the loader */
        mov   (%esp), %esi               /* argc */
        lea   4(%esp), %ecx              /* argv */
        mov   %ecx, %ebp                 /* keep argv: ecx is not preserved across calls */
        lea   (%ecx,%esi,4), %eax
        lea   4(%eax), %edi              /* envp */
        lea   8(%eax), %edx
        cmpl  $0, 4(%eax)
        je    2f
1:      mov   (%edx), %eax               /* skip the environment to reach auxv */
        add   $4, %edx
        test  %eax, %eax
        jne   1b
2:      push  %ebx
        push  %edx
        push  %edi
        push  %ecx
        push  %esi
        call  _init_libc
        push  $__preinit_array_end
        push  $__preinit_array_start
        call  _preinit_array
        add   $8, %esp
        push  $__fini_array_end
        push  $__fini_array_start
        call  _fini_array
        add   $8, %esp
        push  $__init_array_end
        push  $__init_array_start
        call  _init_array
        add   $8, %esp
        push  %edi                       /* main(argc, argv, envp) */
        push  %ebp
        push  %esi
        call  main
        push  %eax
        call  exit
        hlt