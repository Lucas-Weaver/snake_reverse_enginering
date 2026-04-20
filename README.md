# Reverse Engineering Snake
This is a repository holding our groups semester project code

## How it works

This code uses inline hooking to modify the snake executable. The injector script finds the snake process then injects the hook.dll into the process.
Then the dll edits the first instruction of the snakes collision helper function, which is called every game tick to check whether the snake has run into
itself or the apple, and changes it to a jmp instruction that jumps to a custom written function that I wrote, where I then implement custom game logic

## Dependencies 

To use this code you must have the MSCV windows toolchain installed, as well as the original_snake.exe.
This code only works with this executable
## Compilation

compile the hook dll with 
`cl /LD .\hook.cpp`

BEFORE COMPILING INJECTOR SURE THE PATH TO THE DLL IS CORRECT. The injector will not work otherwise
and the injector.exe with 
`cl injector.cpp`


