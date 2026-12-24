windres PCDServerStatus.rc -O coff -o PCDServerStatus_res.o

g++ -std=c++17 -O2 -mwindows -static -static-libgcc -static-libstdc++ PCDServerStatus.cpp PCDServerStatus_res.o -o PCDServerStatus.exe -lcomctl32 -lcomdlg32 -lgdi32 -liphlpapi -lws2_32