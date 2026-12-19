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

    return 0;
}
