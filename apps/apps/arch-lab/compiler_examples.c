/* Build-only C examples: GNU RV32 objdump is embedded in arch-lab at build. */
typedef struct { int x,y; } LabPair;
__attribute__((noinline)) int lab_arithmetic(int a,int b)
{ return (a+b)*3-b; }
__attribute__((noinline)) int lab_loop(int count)
{ int sum=0;for(int i=0;i<count;++i)sum+=i;return sum; }
__attribute__((noinline)) int lab_condition(int a,int b)
{ return a>b?a-b:b-a; }
__attribute__((noinline)) int lab_array_pointer(const int *values,int count)
{ int sum=0;for(int i=0;i<count;++i)sum+=values[i];return sum; }
__attribute__((noinline)) int lab_structure(LabPair value)
{ return value.x+value.y; }
__attribute__((noinline)) int lab_call(int a)
{ return lab_arithmetic(a,2)+lab_condition(a,4); }
__attribute__((noinline)) int lab_recursion(int n)
{ return n<2?n:n*lab_recursion(n-1); }
