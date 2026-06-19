CC     = C:/Users/thega/AppData/Local/Microsoft/WinGet/Packages/BrechtSanders.WinLibs.POSIX.UCRT_Microsoft.Winget.Source_8wekyb3d8bbwe/mingw64/bin/gcc.exe
CFLAGS = -Wall -Wextra -O2
TARGET = mde.exe
SRCS   = src/main.c src/parser.c src/latex.c

$(TARGET): $(SRCS) src/parser.h
	$(CC) $(CFLAGS) -o $(TARGET) $(SRCS)

clean:
	rm -f $(TARGET)
