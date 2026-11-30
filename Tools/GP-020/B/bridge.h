#ifndef GP020B_BRIDGE_H
#define GP020B_BRIDGE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* All coordinates are local meters (x,z), angles radians, time seconds.
   IDs nonzero, never reused per world. Revision starts at 1. */
typedef struct GPBWorld GPBWorld;
typedef struct { float x,z; } GPBVec;
typedef struct { uint64_t id; uint32_t revision; } GPBRef;
typedef enum { GPB_STATIC, GPB_KINEMATIC, GPB_DYNAMIC } GPBType;
typedef struct { uint64_t category, mask; } GPBFilter;
typedef struct { GPBRef shape; uint64_t body; GPBVec point,normal,local_anchor; float fraction; int hit; } GPBHit;
typedef struct { GPBVec position,velocity,displacement; float angle; } GPBState;
typedef struct { GPBHit hit; float separation; } GPBContact;
typedef struct { int bodies,shapes,contacts,bytes; } GPBCounters;
GPBWorld* gpb_create(GPBVec gravity);
void gpb_destroy(GPBWorld*);
uint64_t gpb_body(GPBWorld*,GPBType,GPBVec position,float angle,int fixed_rotation,int bullet,float gravity_scale);
GPBRef gpb_box(GPBWorld*,uint64_t body,GPBVec center,GPBVec half,float angle,float friction,GPBFilter);
GPBRef gpb_segment(GPBWorld*,uint64_t body,GPBVec a,GPBVec b,float friction,GPBFilter);
GPBRef gpb_capsule(GPBWorld*,uint64_t body,GPBVec center,float radius,float half_height,float friction,GPBFilter);
/* Revision compare-and-replace, same shape ID and owning body. */
GPBRef gpb_replace_segment(GPBWorld*,GPBRef expected,GPBVec a,GPBVec b);
int gpb_remove(GPBWorld*,GPBRef expected);
int gpb_valid(GPBWorld*,GPBRef);
int gpb_remove_body(GPBWorld*,uint64_t);
int gpb_velocity(GPBWorld*,uint64_t,GPBVec desired);
int gpb_state(GPBWorld*,uint64_t,GPBState*);
int gpb_step(GPBWorld*); /* fixed 1/60 s, four substeps; once for entire world */
GPBHit gpb_ray(GPBWorld*,GPBVec origin,GPBVec delta,GPBFilter,uint64_t ignore_body);
GPBHit gpb_sweep(GPBWorld*,GPBVec center,float radius,float half_height,GPBVec delta,GPBFilter,uint64_t ignore_body);
int gpb_overlap(GPBWorld*,GPBVec center,float radius,float half_height,GPBFilter,uint64_t ignore_body,GPBRef* out,int capacity);
int gpb_contacts(GPBWorld*,uint64_t body,GPBContact* out,int capacity);
/* Select a supporting contact using caller-owned max slope (min upward normal)
   and separation tolerance; returns hit=0 if unsupported. */
GPBHit gpb_ground(GPBWorld*,uint64_t body,float min_up,float max_separation);
/* Resolve a local anchor only while the exact shape revision is current. */
int gpb_world_anchor(GPBWorld*,GPBRef,GPBVec local,GPBVec* world);
/* Authoritative lifecycle/correction only, not a per-tick movement solve. */
int gpb_correct(GPBWorld*,uint64_t body,GPBVec position,float angle,GPBVec velocity);
GPBCounters gpb_counters(GPBWorld*);
#ifdef __cplusplus
}
#endif
#endif
