/* GCC target definitions for QNX Neutrino 6.5 on x86 with our own start files (replaces gcc/config/i386/nto.h).
   No crti/crtn: constructors are run by crt1.o (programs) or soinit.o through DT_INIT (libraries). */
#undef  DEFAULT_PCC_STRUCT_RETURN
#define DEFAULT_PCC_STRUCT_RETURN 1

#undef TARGET_OS_CPP_BUILTINS
#define TARGET_OS_CPP_BUILTINS()		\
  do						\
    {						\
        builtin_define ("__X86__");		\
        builtin_define ("__QNXNTO__");		\
        builtin_define ("__QNX__");		\
        builtin_define ("__ELF__");		\
        builtin_define ("__LITTLEENDIAN__");	\
        builtin_define ("_QNX_SOURCE");		\
        builtin_define ("__unix__");		\
        builtin_assert ("system=qnx");		\
        builtin_assert ("system=nto");		\
    }						\
  while (0)

#undef THREAD_MODEL_SPEC
#define THREAD_MODEL_SPEC "posix"

#undef STARTFILE_SPEC
#define STARTFILE_SPEC "%{!shared:crt1.o%s crtbegin.o%s} %{shared:soinit.o%s crtbeginS.o%s}"
#undef ENDFILE_SPEC
#define ENDFILE_SPEC "%{!shared:crtend.o%s} %{shared:crtendS.o%s}"

#undef LINK_SPEC
#define LINK_SPEC \
  "-m elf_i386 --hash-style=sysv --build-id=none -z noexecstack -z norelro -z noseparate-code \
   %{shared:-shared -T qnx-so.ld%s -init __qnx_so_init -fini __qnx_so_fini} \
   %{symbolic:-Bsymbolic} %{rdynamic:-export-dynamic} %{static:-Bstatic} \
   %{!shared:%{!static:-dynamic-linker /usr/lib/ldqnx.so.2}}"

#undef LIB_SPEC
#define LIB_SPEC "-lc"
#undef ASM_SPEC
#define ASM_SPEC "--32"

#undef SIZE_TYPE
#define SIZE_TYPE "unsigned int"
#undef PTRDIFF_TYPE
#define PTRDIFF_TYPE "int"
#undef WCHAR_TYPE
#define WCHAR_TYPE "long unsigned int"
#undef WCHAR_TYPE_SIZE
#define WCHAR_TYPE_SIZE BITS_PER_WORD

#define NO_IMPLICIT_EXTERN_C 1
/* no TARGET_POSIX_IO: it only makes the profiling library lock files with fcntl, which our headers leave out */

/* ELF register numbers (esp 4, ebp 5), the ones the assembler uses in .eh_frame. With i386.h's default (esp 5) no
   exception was caught: the unwinder took the wrong stack pointer. */
#undef DBX_REGISTER_NUMBER
#define DBX_REGISTER_NUMBER(n) \
  (TARGET_64BIT ? dbx64_register_map[n] : svr4_dbx_register_map[n])
