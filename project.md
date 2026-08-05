# Project Definition: 7-Zip RPA Format Plugin (Rpa7z)

## 1. Executive Summary
`Rpa7z` is a third-party format extension plugin for the 7-Zip file archiver. The project delivers a compiled Windows Dynamic Link Library (`Rpa7z.dll`) that implements 7-Zip's native Component Object Model (COM) interfaces. Once installed, it allows 7-Zip to seamlessly browse, inspect, and extract obfuscated `.rpa` asset containers used by the Ren'Py Visual Novel Engine without requiring standalone python scripts or command-line utilities.

## 2. Architectural Architecture & Design
The plugin acts as a bridge between 7-Zip's native C++ pipeline and an optimized, embedded Python runtime environment tasked with decoding serialized archive metadata.

## 3. Notes
Only extract for now


You are right—we don't need UPX at all for a 7-Zip plugin. For a development project like this, UPX is a messy complication because compressed DLLs can trigger antivirus false positives and add needless decompression steps inside 7-Zip's memory space.
Instead, the project should focus entirely on stripping the Python runtime down to its bare-metal core. This is the exact approach used by tools like rpaExtract to stay around 6 MB without relying on binary packing tricks.
Here is an updated addition to your project definition that formally documents the Python Stripping Strategy to enforce a minimal file footprint.
------------------------------
## Addendum: Python Runtime Stripping Specification
To maintain a clean installation footprint without using binary packers (like UPX), the project will use an "allow-list" configuration to strip the embedded Python distribution down to its absolute bare minimum.
## 1. Target Footprint Breakdown (Uncompressed)
By removing heavy graphical user interfaces, testing frameworks, and hardware architectures, the uncompressed payload size matches the standard 6.5 MB profile:

* python3.dll / python311.dll Core Interpreter: ~4.5 MB
* Stripped Standard Library Zip (python311.zip): ~2.0 MB
* Rpa7z.dll C++ Plugin Assembly: < 200 KB

## 2. Assembly Blueprint for python311.zip
A standard Python environment includes hundreds of scripts. To parse an .rpa index, 95% of these are stripped. The custom .zip file placed in the Formats/ directory must only retain the following compiled bytecode (.pyc) files:

python311.zip/
│   encodings/            <-- Required for basic string/unicode conversions
│   │   aliases.pyc
│   │   utf_8.pyc
│   │   latin_1.pyc
│   │
│   pickle.pyc            <-- Core RPA Index Deserializer
│   _compat_pickle.pyc
│   struct.pyc            <-- Handles binary packing/unpacking types
│   copyreg.pyc           <-- Required internal dependency for pickle
│   io.pyc                <-- Basic stream interface definitions
│   codecs.pyc            <-- Base decoder engine

Everything else (e.g., tkinter, sqlite3, email, pydoc, distutils, unittest) is completely deleted.
## 3. C++ Environment Isolation Code
To ensure the embedded runtime ignores the user's global machine variables or local system paths (which would cause conflicts or crashes inside 7-Zip), the C++ initialization must enforce a strict, isolated path string pointing directly to our stripped zip:

void InitializeIsolatedPython(const std::wstring& pluginDir) {
    // Prevent Python from looking at environment variables (PYTHONPATH, etc.)
    Py_IgnoreEnvironmentFlag = 1;
    Py_NoUserSiteDirectory = 1;
    Py_NoSiteFlag = 1;

    // Force Python to only search our stripped zip file inside the Formats directory
    std::wstring zipPath = pluginDir + L"\\python311.zip";
    Py_SetPath(zipPath.c_str());

    Py_Initialize();
}

------------------------------
------------------------------
💡 With this stripping logic formally added, your project definition is fully optimized for a lean, native deployment.
Would you like to generate the CMakeLists.txt architecture next to automate compiling the C++ code and pulling in the correct Python headers, or do you want to look at the exact Python code snippet that handles the pickle.loads buffer inside the C++ wrapper?
