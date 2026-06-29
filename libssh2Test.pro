QT += widgets

CONFIG += c++17

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES += \
    main.cpp \
    sftpclient.cpp \
    sftpworker.cpp \
    testwidget.cpp

HEADERS += \
    sftpclient.h \
    sftptypes.h \
    sftpworker.h \
    testwidget.h

FORMS += \
    testwidget.ui

exists(thirdparty/libssh2-sdk/vcpkg-export-20260629-103520/libssh2-sdk.pri): \
    include(thirdparty/libssh2-sdk/vcpkg-export-20260629-103520/libssh2-sdk.pri)

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
