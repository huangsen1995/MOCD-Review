@echo off
setlocal
cd /d "%~dp0.." || exit /b 1
if defined VCVARS64 goto :setup
if "%VSCMD_ARG_TGT_ARCH%"=="x64" goto :ready
set "VSW=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSW%" for /f "usebackq tokens=*" %%I in (`"%VSW%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VCVARS64=%%I\VC\Auxiliary\Build\vcvars64.bat"
:setup
if not exist "%VCVARS64%" (
    echo Install Visual Studio Desktop development with C++ or set VCVARS64.
    exit /b 1
)
call "%VCVARS64%" >nul || exit /b 1
:ready
set "CL=/DNDEBUG %CL%"
msbuild MOCD\MOCD_Source_V2.sln /t:Rebuild /p:Configuration=Release /p:Platform=x64 /m:3 /verbosity:minimal || exit /b 1
if /i "%~1"=="studio" exit /b 0
if not exist .work\build mkdir .work\build
cd .work\build || exit /b 1
set "M=..\..\MOCD"
set "H=..\..\Baselines\mbd-mobs\src\hsd"
set "S=%H%\deps\hitman\sat\glucose30i"
set "A=/nologo /std:c++14 /permissive- /EHsc /O2 /MD /DNDEBUG /D_CRT_SECURE_NO_WARNINGS /FIcstdint /FIclimits /FIalgorithm /FIfunctional /I..\..\Experiments\win /I%H%\deps\hitman\sat\inc /c"
cl %A% %S%\utils\options.cc /Fosatoptions.obj || exit /b 1
cl %A% /I%H% /I%H%\deps\include /I%H%\deps\idman /I%H%\deps\hitman /MP5 ..\..\Experiments\hsd_core.cpp %H%\options.cc %H%\coex_finder.cc %H%\deps\idman\vid_manager.cc %H%\deps\hitman\hit_minimal.cc %H%\deps\hitman\hit_minimum.cc %S%\core\solver.cc %S%\simp\simp_solver.cc %S%\utils\system.cc || exit /b 1
set "B=/nologo /MP6 /utf-8 /std:c++17 /EHsc /O2 /MD /DNDEBUG /DNOMINMAX /I%M% /I%M%\ThirdParty\libclang /I%M%\ThirdParty\z3-solver /c"
cl %B% ..\..\Experiments\measure.cpp %M%\Frontend\SourceParser.cpp %M%\Frontend\Lower.cpp %M%\CNF.cpp %M%\Program.cpp %M%\Encoder.cpp %M%\Algorithm1.cpp %M%\Algorithm2.cpp %M%\Algorithm3.cpp %M%\Cache.cpp %M%\Components.cpp %M%\CrossBranch.cpp %M%\Diagnosis.cpp %M%\Elimination.cpp %M%\Equivalence.cpp %M%\MinDiag.cpp %M%\Partition.cpp %M%\SatSolver.cpp %M%\Search3.cpp %M%\Timing3.cpp %M%\Verify.cpp %M%\Verify2.cpp %M%\Verify3.cpp || exit /b 1
set "LIBS=%M%\ThirdParty\libclang\libclang.lib %M%\ThirdParty\z3-solver\libz3.lib"
set "CORE=SourceParser.obj Lower.obj CNF.obj Program.obj Encoder.obj Algorithm1.obj Algorithm2.obj Algorithm3.obj Cache.obj Components.obj CrossBranch.obj Diagnosis.obj Elimination.obj Equivalence.obj MinDiag.obj Partition.obj SatSolver.obj Search3.obj Timing3.obj Verify.obj Verify2.obj Verify3.obj"
link /DLL /nologo /out:compare.dll measure.obj %CORE% satoptions.obj hsd_core.obj options.obj coex_finder.obj vid_manager.obj hit_minimal.obj hit_minimum.obj solver.obj simp_solver.obj system.obj %LIBS% || exit /b 1
cl %B% ..\..\Experiments\export.cpp ..\..\Experiments\check.cpp ..\..\Experiments\proof_test.cpp || exit /b 1
link /nologo /out:export.exe export.obj SourceParser.obj Lower.obj CNF.obj Program.obj Encoder.obj %LIBS% || exit /b 1
link /nologo /out:check.exe check.obj CNF.obj Program.obj Encoder.obj Algorithm1.obj Algorithm2.obj Algorithm3.obj Cache.obj Components.obj CrossBranch.obj Diagnosis.obj Elimination.obj Equivalence.obj MinDiag.obj Partition.obj SatSolver.obj Search3.obj Timing3.obj Verify.obj Verify2.obj Verify3.obj || exit /b 1
link /nologo /out:proof_test.exe proof_test.obj %CORE% %LIBS% || exit /b 1
