#include "patch.h"

extern void *memset(void *dest, int value, size_t len);
enum { HASH_SLOTS = 1 << 19, MAX_D = 384 };
static int table[HASH_SLOTS], ids_old[LINE_LIMIT], ids_new[LINE_LIMIT];
static unsigned char duplicate[LINE_LIMIT+1], forced[LINE_LIMIT+2];
static int newpos[LINE_LIMIT+1], tails[LINE_LIMIT], predecessor[LINE_LIMIT];
static int xs[LINE_LIMIT+2], ys[LINE_LIMIT+2];
static int old_sum[LINE_LIMIT+2], new_sum[LINE_LIMIT+2], min_old[LINE_LIMIT+2], min_new[LINE_LIMIT+2];
typedef struct { int x, y, removed, added; } Change;
static Change changes[LINE_LIMIT*2+1], edits[MAX_D+1];
static int change_count, rows[(MAX_D+1)*(MAX_D+2)/2];
static int min_int(int a,int b) { return a < b ? a : b; }
static int max_int(int a,int b) { return a > b ? a : b; }

static int same(Line a, Line b) {
  if (a.length != b.length) return 0;
  unsigned n = a.length & ~UNTERMINATED;
  const unsigned char *left = input_bytes+a.start, *right = input_bytes+b.start;
  unsigned i = 0;
  for (; i + 4 <= n; i += 4) {
    uint32_t a, b;
    __builtin_memcpy(&a, left + i, 4);
    __builtin_memcpy(&b, right + i, 4);
    if (a != b) return 0;
  }
  for (; i < n; ++i) if (left[i] != right[i]) return 0;
  return 1;
}
static uint32_t read4(const unsigned char *p) {
  uint32_t value;
  __builtin_memcpy(&value,p,sizeof(value));
  return value;
}
static uint32_t hash_line(Line line) {
  uint32_t n = line.length & ~UNTERMINATED, h = line.length * UINT32_C(0x9e3779b1);
  const unsigned char *s = input_bytes + line.start;
  if (n >= 4) {
    h ^= read4(s) * UINT32_C(0x85ebca77);
    h ^= read4(s+(n-4)/2) * UINT32_C(0xc2b2ae3d);
    h ^= read4(s+((n-4)*3)/4) * UINT32_C(0x27d4eb2f);
    h ^= read4(s+n-4) * UINT32_C(0x165667b1);
  } else for (uint32_t i = 0; i < n; ++i) h = (h ^ s[i]) * UINT32_C(16777619);
  h ^= h >> 15; h *= UINT32_C(0x85ebca6b); return h ^ (h >> 13);
}
/* Fingerprints only select a bucket. Every putative hit is tested byte-for-byte.
 * Many lines deliberately equal at the sampled positions take the general path. */
static int find_slot(Line line, unsigned mask) {
  unsigned s = hash_line(line) & mask;
  for (unsigned probes = 0; probes < 48; ++probes) {
    if (table[s] == 0 || same(old_lines[table[s]-1],line)) return (int)s;
    s = (s+1) & mask;
  }
  return -1;
}
static int index_lines(int lo, int xo, int yn) {
  unsigned count = 4;
  while (count < 2u * (unsigned)(xo-lo)) count *= 2;
  if (count > HASH_SLOTS) return -1;
  memset(table,0,count*sizeof(*table));
  memset(duplicate+lo+1,0,(unsigned)(xo-lo));
  memset(newpos+lo+1,0,(unsigned)(xo-lo)*sizeof(*newpos));
  for (int i=lo; i<xo; ++i) {
    int s = find_slot(old_lines[i],count-1);
    if (s < 0) return -1;
    if (table[s]) duplicate[table[s]] = 1;
    else table[s] = i+1;
    ids_old[i] = table[s];
  }
  int overlap = 0;
  for (int j=lo; j<yn; ++j) {
    int s = find_slot(new_lines[j],count-1);
    if (s < 0) return -1;
    int id = table[s];
    ids_new[j] = id;
    if (id) { overlap = 1; newpos[id] = newpos[id] ? -1 : j+1; }
  }
  return overlap;
}
static int ordered(int lo, int xo, int yn) {
  int length = 0;
  for (int i=lo; i<xo; ++i) {
    int y = newpos[i+1];
    if (duplicate[i+1] || y <= 0) continue;
    int slot = length;
    if (length && newpos[tails[length-1]+1] >= y) {
      int low = 0, high = length;
      while (low < high) {
        int mid = (low+high)/2;
        if (newpos[tails[mid]+1] < y) low = mid+1; else high = mid;
      }
      slot = low;
    }
    predecessor[i] = slot ? tails[slot-1] : -1;
    tails[slot] = i;
    if (slot == length) ++length;
  }
  xs[0] = ys[0] = lo-1; xs[length+1] = xo; ys[length+1] = yn;
  int p = length ? tails[length-1] : -1;
  for (int t=length; t>0; --t) {
    xs[t] = p; ys[t] = newpos[p+1]-1; p = predecessor[p];
  }
  return length;
}
/* Bound the maximum number of additional matches available if a consecutive
 * run of unique candidates is omitted. Prefix minima and suffix maxima check
 * all intervals covering each candidate. See the derivation in the README. */
static void certify(int length) {
  old_sum[0] = new_sum[0] = 0;
  for (int g=0; g<=length; ++g) {
    int x=xs[g]+1, y=ys[g]+1, n=xs[g+1]-x, m=ys[g+1]-y;
    int span=min_int(n,m), front=0, back=0;
    while (front < span && ids_old[x+front] == ids_new[y+front]) ++front;
    while (back < span-front && ids_old[x+n-1-back] == ids_new[y+m-1-back]) ++back;
    old_sum[g+1]=old_sum[g]+n-front-back-1;
    new_sum[g+1]=new_sum[g]+m-front-back-1;
  }
  min_old[0]=min_new[0]=0;
  for (int t=1; t<=length; ++t) {
    min_old[t]=min_int(min_old[t-1],old_sum[t-1]);
    min_new[t]=min_int(min_new[t-1],new_sum[t-1]);
  }
  int ro=old_sum[length+1], rn=new_sum[length+1];
  for (int t=length; t>0; --t) {
    ro=max_int(ro,old_sum[t+1]); rn=max_int(rn,new_sum[t+1]);
    forced[t]=(1+ro<min_old[t] || 1+rn<min_new[t]);
  }
  forced[length+1]=1;
}
static void change(int x,int y,int removed,int added) {
  if (change_count) {
    Change *p=&changes[change_count-1];
    if (p->x+p->removed==x && p->y+p->added==y) {
      p->removed+=removed; p->added+=added; return;
    }
  }
  changes[change_count++]=(Change){x,y,removed,added};
}
static int gap(int x,int y,int end_x,int end_y) {
  while (x<end_x && y<end_y && ids_old[x]==ids_new[y]) {++x; ++y;}
  int n=end_x-x, m=end_y-y;
  if (!n || !m) { if(n||m) change(x,y,n,m); return 1; }
  int depth=0,slot=0;
  rows[0]=0;
  for (int d=1; d<=n+m && d<=MAX_D; ++d) {
    int *prev=&rows[(d-1)*d/2], *row=&rows[d*(d+1)/2];
    for (int e=0; e<=d; ++e) {
      int k=2*e-d;
      int del=(e && prev[e-1]>=0 && prev[e-1]<n) ? prev[e-1]+1 : -1;
      int ins=(e<d && prev[e]>=0 && prev[e]-k-1<m) ? prev[e] : -1;
      int xx=max_int(del,ins), yy=xx-k;
      if (xx<0) { row[e]=-1; continue; }
      while (xx<n && yy<m && ids_old[x+xx]==ids_new[y+yy]) { ++xx; ++yy; }
      row[e]=xx;
      if (xx==n && yy==m) { depth=d; slot=e; goto backtrack; }
    }
  }
  return 0;
backtrack:
  for (int d=depth; d>0; --d) {
    int *prev=&rows[(d-1)*d/2], k=2*slot-d;
    int del=(slot && prev[slot-1]>=0 && prev[slot-1]<n) ? prev[slot-1]+1 : -1;
    int ins=(slot<d && prev[slot]>=0 && prev[slot]-k-1<m) ? prev[slot] : -1;
    if (del>=ins) { edits[d]=(Change){x+del-1,y+del-k,1,0}; --slot; }
    else edits[d]=(Change){x+ins,y+ins-k-1,0,1};
  }
  for (int i=1; i<=depth; ++i) { Change c=edits[i]; change(c.x,c.y,c.removed,c.added); }
  return 1;
}
#define TEXT(literal) append_bytes((const unsigned char*)(literal), sizeof(literal)-1)
static int emit_line(unsigned char op,Line value) {
  if (!append_bytes(&op,1) || !append_bytes(input_bytes+value.start,value.length&~UNTERMINATED)) return 0;
  return (value.length & UNTERMINATED) ? TEXT("\n%\n") : TEXT("\n");
}
static int emit(int n,int m) {
  int hunks=0, deleted=0, inserted=0;
  for (int i=0; i<change_count; ++i) {
    if (!i || changes[i].x-changes[i-1].x-changes[i-1].removed>6) ++hunks;
    deleted+=changes[i].removed; inserted+=changes[i].added;
  }
  if (!(TEXT("makefun-diff/1 old=") && append_number(n) && TEXT(" new=") && append_number(m) &&
        TEXT(" hunks=") && append_number(hunks) && TEXT(" deleted=") && append_number(deleted) &&
        TEXT(" inserted=") && append_number(inserted) && TEXT("\n"))) return 0;
  for (int i=0; i<change_count;) {
    int last=i;
    while (last+1<change_count && changes[last+1].x-changes[last].x-changes[last].removed<=6) ++last;
    Change a=changes[i], b=changes[last];
    int before=min_int(3,a.x), after=min_int(3,n-b.x-b.removed);
    int xs0=a.x-before, ys0=a.y-before, xe=b.x+b.removed+after, ye=b.y+b.added+after;
    if (!(TEXT("@ ") && append_number(xs0+1) && TEXT(" ") && append_number(xe-xs0) &&
          TEXT(" ") && append_number(ys0+1) && TEXT(" ") && append_number(ye-ys0) && TEXT("\n"))) return 0;
    int cursor=xs0;
    for (; i<=last; ++i) {
      Change c=changes[i];
      while (cursor<c.x) if (!emit_line('=',old_lines[cursor++])) return 0;
      for (int j=0; j<c.removed; ++j) if (!emit_line('-',old_lines[cursor+j])) return 0;
      for (int j=0; j<c.added; ++j) if (!emit_line('+',new_lines[c.y+j])) return 0;
      cursor+=c.removed;
    }
    while (cursor<xe) if (!emit_line('=',old_lines[cursor++])) return 0;
  }
  return 1;
}
int write_patch(int n,int m) {
  int lo=0,xo=n,yn=m;
  while (lo<xo && lo<yn && same(old_lines[lo],new_lines[lo])) ++lo;
  while (lo<xo && lo<yn && same(old_lines[xo-1],new_lines[yn-1])) {--xo; --yn;}
  change_count=0;
  if (lo==xo || lo==yn) {
    if (lo!=xo || lo!=yn) change(lo,lo,xo-lo,yn-lo);
  } else {
    int overlap=index_lines(lo,xo,yn);
    if (overlap<0) return 0;
    if (!overlap) change(lo,lo,xo-lo,yn-lo);
    else {
      int length=ordered(lo,xo,yn);
      certify(length);
      int x=lo,y=lo;
      for (int t=1; t<=length+1; ++t) if (forced[t]) {
        if ((x!=xs[t] || y!=ys[t]) && !gap(x,y,xs[t],ys[t])) return 0;
        x=xs[t]+1; y=ys[t]+1;
      }
    }
  }
  return emit(n,m);
}
