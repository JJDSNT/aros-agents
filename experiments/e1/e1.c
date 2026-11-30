#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
typedef enum { IDLE, APPLIED, DENIED, INVALID, DONE, BUSY } Result;
typedef struct { int level, effects; bool allowed; } Env;
typedef struct { bool maintenance, done; } Strategy;
static int propose(const Strategy *s, int level) { return !s->done && level < 3; }
static Result direct(Strategy *s, Env *e) {
 if(e->level<0 || e->level>10) return INVALID;
 if(s->done) return DONE;
 if(!propose(s,e->level)) { if(!s->maintenance) {s->done=true;return DONE;} return IDLE; }
 if(!e->allowed) return DENIED;
 e->level++;e->effects++;return APPLIED;
}
typedef struct { Strategy s; bool busy; } Agent;
static Agent *create(bool maintenance, bool fail) { if(fail)return NULL; Agent *a=calloc(1,sizeof *a);if(a)a->s.maintenance=maintenance;return a; }
static Result step(Agent *a, Env *e) {
 if(a->busy)return BUSY;
 a->busy=true; Result r;
 if(e->level<0 || e->level>10)r=INVALID;
 else if(a->s.done)r=DONE;
 else if(!propose(&a->s,e->level)){if(!a->s.maintenance){a->s.done=true;r=DONE;}else r=IDLE;}
 else if(!e->allowed)r=DENIED;
 else {e->level++;e->effects++;r=APPLIED;}
 a->busy=false;return r;
}
int main(void){unsigned long checks=0;for(int m=0;m<2;m++)for(int trace=0;trace<4096;trace++){Strategy s={m,false};Agent *a=create(m,false);assert(a);Env x={0,0,true},y=x;int t=trace;for(int i=0;i<6;i++,t>>=2){switch(t&3){case 0:x.level=y.level=0;break;case 1:x.allowed=y.allowed=false;break;case 2:x.allowed=y.allowed=true;break;case 3:x.level=y.level=-1;break;}Result p=direct(&s,&x),q=step(a,&y);assert(p==q&&x.level==y.level&&x.effects==y.effects&&s.done==a->s.done);checks++;}free(a);}assert(!create(false,true));Agent *a=create(true,false);assert(a);Env e={0,0,true};a->busy=true;assert(step(a,&e)==BUSY&&e.effects==0);free(a);printf("%lu differential steps; Strategy=%zu Agent=%zu bytes; simulated allocation refusal and busy guard passed\n",checks,sizeof(Strategy),sizeof(Agent));}
