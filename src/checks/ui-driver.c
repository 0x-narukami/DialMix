#include <stdio.h>
extern int __attribute__((ms_abi)) ui_test(void);
extern int __attribute__((ms_abi)) boot_test(void);
int main(int argc,char **argv) {int r=argc>1?boot_test():ui_test();printf("Windows x64 ABI test result = %d\n",r);return r;}
