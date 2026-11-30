#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
typedef enum { IDLE, DONE, DENIED, APPLIED, BUSY, INVALID } Result;
typedef struct { int action; Result no_action; } Proposal;
typedef Proposal (*Decide)(void *, int);
typedef bool (*Allow)(void *, int);
typedef void (*Apply)(void *, int);
typedef struct { void *ctx; Decide decide; Allow allow; Apply apply; bool busy; } Agent;
static Result drive(Agent *a,int observation) {
 if(a->busy) return BUSY;
 a->busy=true;
 Proposal p=a->decide(a->ctx,observation);
 Result r=p.no_action;
 if(p.action) { if(!a->allow(a->ctx,p.action)) r=DENIED; else {a->apply(a->ctx,p.action);r=APPLIED;} }
 a->busy=false;return r;
}
typedef struct { Agent *agent; int effects,last; bool permitted, reenter; Result nested; } Fixture;
static bool allow(void *v,int action){Fixture *f=v;return f->permitted && action>0;}
static void apply(void *v,int action){Fixture *f=v;f->effects++;f->last=action;if(f->reenter)f->nested=drive(f->agent,0);}
static Proposal resource(void *v,int n){(void)v;if(n<0)return (Proposal){0,INVALID};return n<3?(Proposal){1,IDLE}:(Proposal){0,IDLE};}
static Proposal midi(void *v,int n){(void)v;switch(n){case 1:return (Proposal){2,IDLE};case 2:return (Proposal){3,IDLE};case 0:return (Proposal){0,IDLE};default:return (Proposal){0,INVALID};}}
static void scenario(Decide d,int obs,int action){Fixture f={0};Agent a={&f,d,allow,apply,false};f.agent=&a;assert(drive(&a,obs)==DENIED);assert(f.effects==0);f.permitted=true;f.reenter=true;assert(drive(&a,obs)==APPLIED);assert(f.effects==1&&f.last==action&&f.nested==BUSY);assert(!a.busy);f.reenter=false;assert(drive(&a,-1)==INVALID);assert(f.effects==1);}
int main(void){scenario(resource,0,1);scenario(midi,1,2);scenario(midi,2,3);Fixture f={0};Agent a={&f,resource,allow,apply,false};assert(drive(&a,3)==IDLE&&f.effects==0);a.decide=midi;assert(drive(&a,0)==IDLE&&f.effects==0);printf("3 independent action scenarios, 2 idle scenarios passed; Agent=%zu bytes\n",sizeof(Agent));}
