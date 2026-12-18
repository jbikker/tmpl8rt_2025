rd .vs /S /Q

rem CMake build folders (command line and Visual Studio 'Open Folder')
rd build /S /Q
rd out /S /Q

cd "1. Basics"
rd x64\debug /S /Q
rd x64\release /S /Q
rd x64 /S /Q
del buildlog.txt
rem CMake executables (Windows and Linux names)
del /Q basics.exe basics_debug.exe basics_debug.pdb basics_debug.ilk basics basics_debug
cd ..
