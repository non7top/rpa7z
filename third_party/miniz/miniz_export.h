// miniz_export.h
//
// Minimal stand-in for the CMake-generated export header miniz normally
// ships with (via GenerateExportHeader). We only ever build tinfl as a
// static object linked directly into Rpa7z.dll, so no dllexport/dllimport
// decoration is needed.

#ifndef MINIZ_EXPORT_H
#define MINIZ_EXPORT_H

#define MINIZ_EXPORT

#endif
