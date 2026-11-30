#include "bridge.h"
int gpb_c_abi_probe(void) {
 GPBVec g={0,-9.81f};
 GPBWorld* w=gpb_create(g);
 if(!w)return 0;
 gpb_destroy(w);return 1;
}
