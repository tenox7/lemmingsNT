all: lemmings.exe

#CFLAGS = /nologo /O2 /W3
CFLAGS = -I. -D_AXP64_=1 -D_ALPHA64_=1 -DALPHA=1 -DWIN64 -D_WIN64 -DWIN32 -D_WIN32  -Wp64 -W4 -Ap64 -nologo

lemmings.exe: main.obj game.obj menu.obj render.obj dat.obj level.obj sprite.obj sound.obj lemmings.res
	link /nologo /subsystem:windows main.obj game.obj menu.obj render.obj dat.obj level.obj sprite.obj sound.obj lemmings.res user32.lib gdi32.lib kernel32.lib winmm.lib /out:lemmings.exe

main.obj: main.c game.h render.h sprite.h sound.h menu.h
	cl $(CFLAGS) /c main.c

game.obj: game.c game.h render.h level.h sprite.h sound.h dat.h resource.h
	cl $(CFLAGS) /c game.c

menu.obj: menu.c menu.h game.h level.h sprite.h render.h sound.h
	cl $(CFLAGS) /c menu.c

render.obj: render.c render.h
	cl $(CFLAGS) /c render.c

dat.obj: dat.c dat.h resource.h
	cl $(CFLAGS) /c dat.c

level.obj: level.c level.h dat.h resource.h
	cl $(CFLAGS) /c level.c

sprite.obj: sprite.c sprite.h dat.h resource.h
	cl $(CFLAGS) /c sprite.c

sound.obj: sound.c sound.h dat.h resource.h
	cl $(CFLAGS) /c sound.c

lemmings.res: lemmings.rc resource.h
	rc lemmings.rc

clean:
	del *.obj *.res lemmings.exe
