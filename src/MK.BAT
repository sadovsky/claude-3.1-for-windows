cl -c -AS -G2sw -Oas -Zpe -W2 claude.c
rc -r claude.rc
link /NOD /NOE claude,claude.exe,,libw slibcew,claude.def
rc -31 claude.res claude.exe
