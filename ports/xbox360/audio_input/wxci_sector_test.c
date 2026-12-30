#include "wxci_sector.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    unsigned char b[16];
    memset(b, 0x7d, sizeof(b));
    assert(jet2_wxci_complete(b, 19, 16, 8, 3));
    for (unsigned i=0; i!=3; ++i) assert(b[i]==0x7d);
    for (unsigned i=3; i!=8; ++i) assert(b[i]==0);
    for (unsigned i=8; i!=16; ++i) assert(b[i]==0x7d);
    memset(b, 0x7d, sizeof(b));
    assert(!jet2_wxci_complete(b, 19,16,8,2));
    assert(!jet2_wxci_complete(b, 19,16,8,4));
    assert(!jet2_wxci_complete(b, 19,19,8,0));
    assert(!jet2_wxci_complete(b, 19,-1,8,8));
    assert(!jet2_wxci_complete(b, 19,0,-1,8));
    assert(jet2_wxci_complete(b, 19,0,8,8));
    for (unsigned i=0; i!=16; ++i) assert(b[i]==0x7d);
    char path[8];
    assert(jet2_wxci_path(path,sizeof(path),"D:/","a"));
    assert(strcmp(path,"D:/a")==0);
    assert(!jet2_wxci_path(path,sizeof(path),"D:/","abcde"));
    assert(jet2_wxci_path(path,sizeof(path),"D:/","abcd"));
    assert(!jet2_wxci_path(path,0,"",""));
    puts("WXCI sector boundaries PASS"); return 0;
}
