#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "runtime.h"
int main(void){
    unsigned returned;
    int ok=probe_guest(&returned);
    printf("%u emitted, %u synthetic returns, %u unresolved, checks %s\n",
           TARGET_COUNT,returned,TARGET_COUNT-returned,ok?"PASS":"FAIL");
    return !ok;
}
