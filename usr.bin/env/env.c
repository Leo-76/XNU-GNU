#include "libc.h"
int main(void) { for (int i = 0; environ[i]; i++) puts_(environ[i]); return 0; }
