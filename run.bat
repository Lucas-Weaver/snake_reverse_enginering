@echo off
taskkill /F /IM snake_original.exe /T 2>nul
start snake_original.exe
:: wait for it to start, then inject
injector.exe
