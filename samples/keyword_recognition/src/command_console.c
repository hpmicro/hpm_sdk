/*
 * Copyright (c) 2026 HPMicro
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "command_console.h"
#include "hpm_debug_console.h"

typedef struct {
    char name[32];
    int labels[HPM_KWS_CMD_MAX_LABEL_LEN];
    int count;
} voice_command_t;

/* Each occupied slot keeps its ID until the command is deleted. */
static voice_command_t commands[CONFIG_HPM_KWS_COMMAND_CAPACITY];
static bool table_changed;

static void print_help(void)
{
    printf("help, ?           show commands\n"
           "list, ls          list voice commands and pronunciations\n"
           "add <name> <syllables...>  add by pinyin or label number, e.g. add 开灯 kai deng\n"
           "del <id|name>, rm <id|name>  delete a voice command\n"
           "clear             delete all voice commands\n"
           "rec               record for 2 seconds\n"
           "Press b to record.\n");
}

static void list_commands(void)
{
    printf("Voice commands:\n");
    for (int id = 0; id < CONFIG_HPM_KWS_COMMAND_CAPACITY; id++) {
        const voice_command_t *cmd = &commands[id];
        if (cmd->count) {
            printf("  [%d] %s :", id, cmd->name);
            for (int i = 0; i < cmd->count; i++) {
                printf(" %s", hpm_kws_label_name(cmd->labels[i]));
            }
            printf("\n");
        }
    }
}

static int decimal_index(const char *token, int limit)
{
    if (*token < '0' || *token > '9') {
        return -1;
    }
    char *end;
    long value = strtol(token, &end, 10);
    return *end == '\0' && value >= 0 && value < limit ? (int)value : -1;
}

static int syllable_index(const char *token)
{
    if (*token >= '0' && *token <= '9') {
        int label = decimal_index(token, HPM_KWS_NUM_CLASSES);
        return hpm_kws_label_name(label) != NULL ? label : -1;
    }
    const char *name;
    for (int i = 0; (name = hpm_kws_label_name(i)) != NULL; i++) {
        if (strcmp(name, token) == 0) {
            return i;
        }
    }
    return -1;
}

static void add_command(void)
{
    voice_command_t cmd = {0};
    char *name = strtok(NULL, " \t");
    if (!name || strlen(name) >= sizeof(cmd.name)) {
        printf("Use add <name> <syllables...> with a name of at most %u bytes.\n", (unsigned int)sizeof(cmd.name) - 1);
        return;
    }
    char *token;
    while ((token = strtok(NULL, " \t")) != NULL) {
        if (cmd.count == HPM_KWS_CMD_MAX_LABEL_LEN) {
            printf("Too many syllables (maximum %d).\n", HPM_KWS_CMD_MAX_LABEL_LEN);
            return;
        }
        int label = syllable_index(token);
        if (label < 0) {
            printf("Unknown syllable: %s\n", token);
            return;
        }
        cmd.labels[cmd.count++] = label;
    }
    if (cmd.count == 0) {
        printf("Usage: add <name> <syllables...>\n");
        return;
    }
    strcpy(cmd.name, name);
    for (int id = 0; id < CONFIG_HPM_KWS_COMMAND_CAPACITY; id++) {
        if (commands[id].count == 0) {
            commands[id] = cmd;
            table_changed = true;
            printf("Added [%d] %s\n", id, cmd.name);
            list_commands();
            return;
        }
    }
    printf("Command table is full.\n");
}

static void delete_command(void)
{
    char *target = strtok(NULL, " \t");
    if (!target || strtok(NULL, " \t") != NULL) {
        printf("Usage: del <id|name>\n");
        return;
    }
    int id = decimal_index(target, CONFIG_HPM_KWS_COMMAND_CAPACITY);
    if (id < 0) {
        for (id = 0; id < CONFIG_HPM_KWS_COMMAND_CAPACITY; id++) {
            if (commands[id].count && strcmp(commands[id].name, target) == 0) {
                break;
            }
        }
    }
    if (id == CONFIG_HPM_KWS_COMMAND_CAPACITY || !commands[id].count) {
        printf("Command not found: %s\n", target);
        return;
    }
    printf("Deleted [%d] %s\n", id, commands[id].name);
    commands[id].count = 0;
    table_changed = true;
    list_commands();
}

static bool dispatch(char *line)
{
    char *op = strtok(line, " \t");
    if (op == NULL) {
        return false;
    }
    if (strcmp(op, "add") == 0) {
        add_command();
    } else if (strcmp(op, "del") == 0 || strcmp(op, "rm") == 0) {
        delete_command();
    } else if (strcmp(op, "list") == 0 || strcmp(op, "ls") == 0) {
        list_commands();
    } else if (strcmp(op, "clear") == 0 && strtok(NULL, " \t") == NULL) {
        memset(commands, 0, sizeof(commands));
        table_changed = true;
        printf("All commands cleared.\n");
    } else if (strcmp(op, "help") == 0 || strcmp(op, "?") == 0) {
        print_help();
    } else if (strcmp(op, "rec") == 0 && strtok(NULL, " \t") == NULL) {
        return true;
    } else {
        printf("Unknown command. Type help.\n");
    }
    return false;
}

static bool prepare_commands(hpm_kws_context_t *ctx)
{
    const hpm_kws_config_t config = {.min_score = -7.0f, .min_margin = 1.7f};
    if (!table_changed) {
        return true;
    }
    if (hpm_kws_init(ctx, &config) != HPM_KWS_OK) {
        printf("Recognizer initialization failed.\n");
        return false;
    }
    int count = 0;
    for (int id = 0; id < CONFIG_HPM_KWS_COMMAND_CAPACITY; id++) {
        const voice_command_t *cmd = &commands[id];
        if (cmd->count) {
            if (hpm_kws_add_command(ctx, id, cmd->labels, cmd->count) != HPM_KWS_OK) {
                printf("Command registration failed: %s\n", cmd->name);
                return false;
            }
            count++;
        }
    }
    if (count == 0) {
        printf("No voice commands. Use add <name> <syllables...>.\n");
        return false;
    }
    table_changed = false;
    return true;
}

void command_console_init(void)
{
    static const voice_command_t defaults[] = {
        {"打开麦克风", {57, 148, 191, 152, 89}, 5},
        {"音量加", {364, 176, 134}, 3},
        {"查询电量", {30, 356, 67, 176}, 4},
    };

    memcpy(commands, defaults, sizeof(defaults) < sizeof(commands) ? sizeof(defaults) : sizeof(commands));
    table_changed = true;
    print_help();
    list_commands();
}

const char *command_console_name(int id)
{
    return commands[id].name;
}

void command_console_wait_for_record(hpm_kws_context_t *ctx)
{
    char line[192];
    size_t len = 0;
    bool overflow = false;
    printf("> ");
    while (1) {
        uint8_t c = console_receive_byte();
        if (c == 'b' && len == 0 && !overflow) {
            printf("b\n");
            if (prepare_commands(ctx)) {
                return;
            }
            printf("> ");
        } else if (c == '\r' || c == '\n') {
            if (len == 0 && !overflow) {
                continue;
            }
            printf("\n");
            line[len] = '\0';
            if (overflow) {
                printf("Command line too long.\n");
            } else if (dispatch(line) && prepare_commands(ctx)) {
                return;
            }
            len = 0;
            overflow = false;
            printf("> ");
        } else if (!overflow && (c == '\b' || c == 0x7f)) {
            if (len) {
                do {
                    len--;
                } while (len && ((unsigned char)line[len] & 0xc0) == 0x80);
                printf("\b \b");
            }
        } else if (!overflow && (c >= ' ' || c == '\t')) {
            if (len == sizeof(line) - 1) {
                overflow = true;
            } else {
                line[len++] = c;
                console_send_byte(c);
            }
        }
    }
}
