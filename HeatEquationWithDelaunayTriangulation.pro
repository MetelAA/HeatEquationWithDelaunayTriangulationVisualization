QT += widgets

CONFIG += c++17

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0


INCLUDEPATH += $$PWD/third_party


SOURCES += \
    AnalyticalSolution/AnalyticalEquation.cpp \
    AnalyticalSolution/AnalyticalSolution.cpp \
    NumericSolution/FiniteElementMethod/FiniteElementMethodHeatEquation.cpp \
    NumericSolution/NumericSolution.cpp \
    SolutionController.cpp \
    Triangulation/DCEL.cpp \
    Triangulation/DelaunayTree.cpp \
    Triangulation/DelaunayTriangulation.cpp \
    heatmapplayerwindow.cpp \
    main.cpp \
    mainwindow.cpp

HEADERS += \
    AnalyticalSolution/AnalyticalEquation.h \
    AnalyticalSolution/AnalyticalSolution.h \
    DTO.h \
    NumericSolution/FiniteElementMethod/FiniteElementMethodHeatEquation.h \
    NumericSolution/NumericSolution.h \
    ReadWriteFiles/cereal_f.h \
    SolutionController.h \
    Triangulation/DCEL.h \
    Triangulation/DelaunayTree.h \
    Triangulation/DelaunayTriangulation.h \
    Triangulation/Point_2.h \
    Triangulation/vector_stuff.h \
    heatmapplayerwindow.h \
    magic_constants.h \
    mainwindow.h

FORMS += \
    mainwindow.ui

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target