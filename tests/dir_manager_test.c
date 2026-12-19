#include <stdio.h>
#include "dir_manager.h"

int main(void)
{
    printf("MYLS TEST\n");
    myls("test_dir");

    printf("\nMYDU TEST - Hard link tracking ON\n");
    mydu("test_dir", 1);

    printf("\nMYDU TEST - Hard link tracking OFF\n");
    mydu("test_dir", 0);

printf("\nEMPTY DIRECTORY TEST\n");
myls("empty_test");
mydu("empty_test", 1);

printf("\nINVALID DIRECTORY TEST\n");
myls("not_existing");
mydu("not_existing", 1);

printf("\nDEEP DIRECTORY TEST\n");
mydu("deep_test", 1);

printf("\nLARGE FILE TEST\n");
mydu("large_test", 1);

    return 0;
}
