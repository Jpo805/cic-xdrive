/* The real worker against a simulated E70 whose LMV_84 refuses the bench mode (7F 22 31). */
#include "module.c"
#include <assert.h>

static pthread_mutex_t wire=PTHREAD_MUTEX_INITIALIZER;
static int dsc=0xc5,passive,off,on,clears,bad_reply,scans;

static int get(int *v){int r;pthread_mutex_lock(&wire);r=*v;pthread_mutex_unlock(&wire);return r;}
static void put(int *v,int to){pthread_mutex_lock(&wire);*v=to;pthread_mutex_unlock(&wire);}
static void capture(void *ctx,const char *s){(void)ctx;(void)s;}
static int begin(void *ctx,int clear){(void)ctx;(void)clear;return 0;}
static void end(void *ctx){(void)ctx;}
static int query(void *ctx,unsigned addr,const unsigned char *q,unsigned len,
 unsigned char *r,unsigned *n,unsigned *nrc,unsigned ms)
{
    int rc=0;
    (void)ctx;(void)ms;
    pthread_mutex_lock(&wire);
    memset(r,0,512);
    if(q[0]==0x1a) {
        r[0]=0x5a;r[1]=0x80;
        r[10]=addr==0x29?0x0b:0x12;r[11]=addr==0x29?dsc:0x30;
        *n=31;
    } else if(q[0]==0x18) {                    /* one DSC fault, as the switch leaves it */
        memcpy(r,"\x58\1\x5d\xe8\xa0",5);*n=5;
        if(addr==0x29) scans++;
    } else if(q[0]==0x31) {
        assert(addr==0x29 && len==3 && q[1]==0x20 && q[2]<=1);
        if(q[2]) off++; else on++;
        passive=q[2];
        memcpy(r,"\x71\x20",2);r[2]=q[2]&&bad_reply?0:q[2];*n=3;
    } else if(q[0]==0x14) { clears++;r[0]=0x54;*n=1; }
    else {
        assert(q[0]==0x22 && addr==0x19);      /* the bench mode is never written */
        if(q[2]==0x12) { memcpy(r,"\x7f\x22\x31",3);*n=3;*nrc=0x31;rc=1; }
        else { memcpy(r,q,3);r[0]=0x62;r[3]=q[2]==4?2:0;*n=5; }
    }
    pthread_mutex_unlock(&wire);
    return rc;
}
void bd_moip_transport(BdTransport *t)
{
    memset(t,0,sizeof *t);
    t->open=begin;t->query=query;t->close=end;
}
static int sample(void *ctx,const void *parcel,unsigned char *buf,unsigned cap)
{
    (void)ctx;
    assert(cap>=8);
    memcpy(buf,parcel,8);
    return 8;
}
/* Zero speed keeps arriving; waits until the worker rests with all the counters reached. */
static int settled(int want_off,int want_on)
{
    static const unsigned char zero[8]={0,0,0,0xe7,0,0,0,0};
    struct timespec tick={0,50000000};
    int i,idle;
    for(i=0;i<100;i++) {
        event(NULL,CICFW_MOD_EV_DATA_UPDATE,231,zero);
        nanosleep(&tick,NULL);
        pthread_mutex_lock(&lock);
        idle=initialized && !busy && !again;
        pthread_mutex_unlock(&lock);
        if(idle && get(&scans) && get(&off)==want_off && get(&on)==want_on) return 1;
    }
    return 0;
}
static void row(char *out,int i)
{
    char list[32][CICFW_ROW_MAX];
    assert(rows(NULL,list,32)>i);
    strcpy(out,list[i]);
}
int main(void)
{
    CicFwHostV1 h={0};
    void *self;
    char text[CICFW_ROW_MAX];
    h.abi_major=CICFW_MODULE_ABI_MAJOR;
    h.log=capture;
    h.parcel_bytes=sample;
    assert(!start(&h,&self));
    assert(settled(0,0));
    choose(NULL,AUTO);                         /* never at startup */
    assert(!automatic);
    row(text,TOGGLE);assert(!strcmp(text,"Desactivar xDrive"));
    choose(NULL,TOGGLE);                       /* asks first, and says what may come on */
    assert(confirm_bench && settled(0,0));
    row(text,2);assert(strstr(text,"ABS"));
    choose(NULL,0);
    assert(!confirm_bench && settled(0,0));
    choose(NULL,TOGGLE);
    choose(NULL,4);
    assert(settled(1,0) && get(&passive)==1);
    row(text,0);assert(!strcmp(text,"xDrive: Desactivado"));
    assert(current.fault_count==1 && !get(&clears));   /* 5DE8 stays for the owner to read */
    assert(!check_off);                        /* not repeated by itself */
    choose(NULL,TOGGLE);
    assert(settled(1,1) && !get(&passive) && !get(&clears));
    row(text,0);assert(!strcmp(text,"xDrive: Activado"));
    put(&bad_reply,1);                         /* off without confirmation: back to normal */
    choose(NULL,TOGGLE);
    choose(NULL,4);
    assert(settled(2,2) && !get(&passive));
    row(text,0);assert(!strcmp(text,"xDrive: Activado"));
    stop(self);
    put(&dsc,0xca);put(&off,0);put(&on,0);put(&scans,0);put(&bad_reply,0);
    assert(!start(&h,&self));                  /* E84: its DSC keeps the bench mode only */
    assert(settled(0,0));
    choose(NULL,TOGGLE);
    assert(!confirm_bench && settled(0,0));
    row(text,TOGGLE);assert(strstr(text,"no disponible"));
    stop(self);
    return 0;
}
