#ifndef __SINGLE_INST_H__
#define __SINGLE_INST_H__

#include <glib.h>

G_BEGIN_DECLS


typedef enum _SingleInstResult  SingleInstResult;

enum _SingleInstResult
{
    SINGLE_INST_SERVER,
    SINGLE_INST_CLIENT,
    SINGLE_INST_ERROR
};

typedef void (*SingleInstCallback)(const char* cwd, int screen);

typedef struct
{
    const char* prog_name;
    SingleInstCallback cb;
    const GOptionEntry* opt_entries;
    int screen_num;
    GIOChannel* io_channel;
    int sock;
    guint io_watch;
} SingleInstData;

SingleInstResult single_inst_init(SingleInstData* data);
void single_inst_finalize(SingleInstData* data);

G_END_DECLS

#endif
