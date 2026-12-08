@echo off
rem Runs the German Whist automated test suite on this computer and writes
rem the results to TEST-RESULTS.TXT in this folder. It plays 11,000
rem computer-versus-computer hands; allow about ten minutes.
echo Running German Whist automated tests. Please wait...
gw_tests.exe 1000 40 60 > TEST-RESULTS.TXT 2>&1
if errorlevel 1 (echo SOME TESTS FAILED. See TEST-RESULTS.TXT.) else (echo ALL TESTS PASSED. See TEST-RESULTS.TXT.)
if exist gw_test_data rmdir /s /q gw_test_data
pause
