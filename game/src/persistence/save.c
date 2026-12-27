#include "persistence/save.h"
#ifdef _WIN32
// Avoid pulling the Win32 drawing API into raylib's namespace.
__declspec(dllimport) int __stdcall MoveFileExA(const char *,const char *,unsigned long);
#endif

bool WriteSave(const char *path,SaveWriter writer,const void *data)
{
    char temp[512];
    if(snprintf(temp,sizeof temp,"%s.tmp",path)>=(int)sizeof temp) return false;
    FILE *file=fopen(temp,"wb");
    if(!file) return false;
    bool ok=writer(file,data);
    if(fclose(file) || !ok) return false;
#ifdef _WIN32
    return MoveFileExA(temp,path,1|8)!=0;
#else
    return rename(temp,path)==0;
#endif
}
