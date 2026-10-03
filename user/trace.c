#include "kernel/param.h"
#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int
main(int argc, char *argv[])
{
  int i;
  char *nargv[MAXARG];

  // Cần một ô NULL sau các tham số lệnh: argc - 2 phải nhỏ hơn MAXARG.
  if(argc < 3 || argc - 2 >= MAXARG ||
     (argv[1][0] < '0' || argv[1][0] > '9')){
    fprintf(2, "Usage: %s mask command\n", argv[0]);
    exit(1);
  }

  if (trace(atoi(argv[1])) < 0) {
    fprintf(2, "%s: trace failed\n", argv[0]);
    exit(1);
  }
  
  // exec thay ảnh chương trình, nhưng giữ PID và trace_mask đã đặt ở kernel.
  for(i = 2; i < argc; i++){
    nargv[i-2] = argv[i];
  }
  nargv[argc-2] = 0;
  exec(nargv[0], nargv);
  fprintf(2, "trace: exec failed\n");
  exit(1);
}
