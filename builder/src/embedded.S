// A read-only data resource, shared with the host integration tests.
#ifdef _WIN32
    .section .rdata,"dr"
#else
    .section .rodata
#endif
    .balign 16
    .global embedded_package
embedded_package:
    .incbin "build/InitialD-083.idpkg"
end_package:
    .balign 4
    .global embedded_package_size
embedded_package_size:
    .long end_package-embedded_package
#ifndef _WIN32
    .section .note.GNU-stack,"",@progbits
#endif
