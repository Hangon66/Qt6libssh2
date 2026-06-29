# libssh2 SDK (vcpkg export)
# Usage: include(thirdparty/libssh2-sdk/vcpkg-export-20260629-103520/libssh2-sdk.pri) in your .pro file

LIBSSH2_SDK_ROOT = $$PWD/installed/x64-windows

# Include paths
INCLUDEPATH += $$LIBSSH2_SDK_ROOT/include

# Library paths
LIBS += -L$$LIBSSH2_SDK_ROOT/lib

# Libraries
LIBS += -llibssh2 -llibssl -llibcrypto -lz

# Windows-specific: copy runtime DLLs to output directory
win32 {
    LIBSSH2_BIN = $$shell_path($$LIBSSH2_SDK_ROOT/bin)

    # Collect all required DLLs
    LIBSSH2_DLLS = libssh2.dll libssl-3-x64.dll libcrypto-3-x64.dll z.dll legacy.dll

    CONFIG(release, debug|release): DLL_DEST = $$shell_path($$OUT_PWD/release)
    else: DLL_DEST = $$shell_path($$OUT_PWD/debug)

    for(dll, LIBSSH2_DLLS) {
        QMAKE_POST_LINK += $$quote(copy /Y \"$$LIBSSH2_BIN\\$$dll\" \"$$DLL_DEST\"$$escape_expand(\n\t))
    }
}
