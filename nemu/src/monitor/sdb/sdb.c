/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include <isa.h>
#include <cpu/cpu.h>
#include <readline/readline.h>
#include <readline/history.h>
#include <memory/vaddr.h>
#include <memory/paddr.h>

static int is_batch_mode = false;

void init_regex();
void init_wp_pool();
void add_watchpoint(char *expr);
void delete_watchpoint(int no);
void print_watchpoint(void);
word_t expr(char *e, bool *success);

/* We use the `readline' library to provide more flexibility to read from stdin. */
static char* rl_gets() {
  static char *line_read = NULL;

  if (line_read) {
    free(line_read);
    line_read = NULL;
  }

  line_read = readline("(nemu) ");

  if (line_read && *line_read) {
    add_history(line_read);
  }

  return line_read;
}

static int cmd_c(char *args) {
  cpu_exec(-1);
  return 0;
}


static int cmd_q(char *args) {
    nemu_state.state = NEMU_QUIT;
    return -1;
}

static int cmd_help(char *args);

static int cmd_si(char *args){
    uint64_t n = 1;
    if (args != NULL && *args){
        if(sscanf(args, "%lu", &n) !=1){
           printf("Invalid number: %s\n", args);
           return 0;
        }
    }
    cpu_exec(n);
    return 0;
}

static int cmd_info(char *args) {
    if (args == NULL || *args == '\0') {
        printf("Usage: info r\n");
        return 0;  
    }

    if (args[0] == 'r') {
        isa_reg_display();  
    }
    if (args[0] == 'w'){
        print_watchpoint();
    }
    else {
        printf("Unknown subcommand '%s'. Only 'info r or info w' is supported.\n", args);
    }

    return 0; 
}

static int cmd_p(char *args) {
    if (args == NULL){
        printf("No expression given\n");
        return 0;
    }
    bool success = false;
    word_t value = expr(args, &success);
    if (!success) {
        printf("Error!: Wrong expression %s\n", args);
        return 0;
    } 
    printf("%u\n", value);
    return 0;
    }

int cmd_x(char *args) {
  if (args == NULL) {
    printf("Usage: x N addr\n");
    return 0;
  }

  int N;
  uint32_t addr;

  if (sscanf(args, "%d %x", &N, &addr) != 2) {
    printf("Invalid arguments. Example: x 10 0x80000000\n");
    return 0;
  }

 if (addr < PMEM_LEFT || addr > PMEM_RIGHT) {
  printf("Address 0x%08x is out of memory range [0x%08x ~ 0x%08x]\n",
          addr, PMEM_LEFT, PMEM_RIGHT);
  return 0;
 }

  for (int i = 0; i < N; i++) {
    uint32_t data = vaddr_read(addr, 4);
    printf("0x%08x: 0x%08x\n", addr, data);
    addr += 4;  
  }

  return 0;
}

static int cmd_w(char *args) {
    if (args == NULL) {
        printf("Usage: w EXPR\n");
        return 0;
    }
    add_watchpoint(args);
    return 0;
}

static int cmd_d(char *args) {
  int no;
  if (args == NULL || sscanf(args, "%d", &no) != 1) {
    printf("Usage: d NO\n");
    return 0;
  }
  delete_watchpoint(no);
  return 0;
}

static struct {
  const char *name;
  const char *description;
  int (*handler) (char *);
} cmd_table [] = {
  { "help", "Display information about all supported commands", cmd_help },
  { "c", "Continue the execution of the program", cmd_c },
  { "q", "Exit NEMU", cmd_q },
  { "si", "Single step execution, optionally with N steps", cmd_si },
  { "info", "Print register information or watchopint information: info r or info w", cmd_info },
  { "x", "Examine memory: x N ADDRESS", cmd_x },
  { "p", "Expression evaluation", cmd_p },
  { "w", "Set a watchpoint: w EXPR", cmd_w},
  { "d", "Delete a watchpoint: d N", cmd_d},

  /* TODO: Add more commands */

};

#define NR_CMD ARRLEN(cmd_table)

static int cmd_help(char *args) {
  /* extract the first argument */
  char *arg = strtok(NULL, " ");
  int i;

  if (arg == NULL) {
    /* no argument given */
    for (i = 0; i < NR_CMD; i ++) {
      printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
    }
  }
  else {
    for (i = 0; i < NR_CMD; i ++) {
      if (strcmp(arg, cmd_table[i].name) == 0) {
        printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
        return 0;
      }
    }
    printf("Unknown command '%s'\n", arg);
  }
  return 0;
}

void sdb_set_batch_mode() {
  is_batch_mode = true;
}

void sdb_mainloop() {
  if (is_batch_mode) {
    cmd_c(NULL);
    return;
  }

  for (char *str; (str = rl_gets()) != NULL; ) {
    char *str_end = str + strlen(str);

    /* extract the first token as the command */
    char *cmd = strtok(str, " ");
    if (cmd == NULL) { continue; }

    /* treat the remaining string as the arguments,
     * which may need further parsing
     */
    char *args = cmd + strlen(cmd) + 1;
    if (args >= str_end) {
      args = NULL;
    }

#ifdef CONFIG_DEVICE
    extern void sdl_clear_event_queue();
    sdl_clear_event_queue();
#endif

    int i;
    for (i = 0; i < NR_CMD; i ++) {
      if (strcmp(cmd, cmd_table[i].name) == 0) {
        if (cmd_table[i].handler(args) < 0) { return; }
        break;
      }
    }

    if (i == NR_CMD) { printf("Unknown command '%s'\n", cmd); }
  }
}

//test exper:
void test_expr() {
  FILE *fp = fopen("/home/zuming/ics2024/nemu/tools/gen-expr/build/input", "r");
  if (fp == NULL) perror("test_expr error");

  char *e = NULL;
  word_t correct_res;
  size_t len = 0;
  ssize_t read;
  bool success = false;

  while (true) {
    if(fscanf(fp, "%u ", &correct_res) == -1) break;
    read = getline(&e, &len, fp);
    e[read-1] = '\0';
    
    word_t res = expr(e, &success);
    
    assert(success);
    if (res != correct_res) {
      puts(e);
      printf("expected: %u, got: %u\n", correct_res, res);
      assert(0);
    }
  }
  fclose(fp);
  if (e) free(e);

  Log("expr test pass");
}

void init_sdb() {
  /* Compile the regular expressions. */
  init_regex();

  /* test math expression calculation */
//  test_expr();

  /* Initialize the watchpoint pool. */
  init_wp_pool();
}
