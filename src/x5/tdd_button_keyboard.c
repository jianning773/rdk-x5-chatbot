/**
 * @file tdd_button_keyboard.c
 * @brief Read X5 GPIO KEY and terminal input through the TuyaOpen button driver.
 * @version 0.1
 * @copyright Copyright (c) 2021-2026 Tuya Inc. All Rights Reserved.
 */

#include "tdd_button_keyboard.h"
#include "tal_log.h"
#include "tuya_error_code.h"

#include "tal_api.h"

#include <stdio.h>
#include <string.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <glob.h>
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>

/***********************************************************
************************macro define************************
***********************************************************/
#define BUTTON_NAME_LEN 32

/***********************************************************
***********************typedef define***********************
***********************************************************/
typedef struct {
    char name[BUTTON_NAME_LEN];
    char key_char;  // uppercase key character to match
    BUTTON_CFG_T cfg;
    struct termios orig_termios;
    int termios_saved;
    int key_fd;
    uint8_t key_pressed;  // Record key pressed state
    uint64_t last_press_time;  // Last time the target character was read (milliseconds)
} BUTTON_CTX_T;

/***********************************************************
********************function declaration********************
***********************************************************/


/***********************************************************
***********************variable define**********************
***********************************************************/


/***********************************************************
***********************function define**********************
***********************************************************/
static OPERATE_RET __add_new_button(char *name, BUTTON_CFG_T *data, DEVICE_BUTTON_HANDLE *handle)
{
    BUTTON_CTX_T *p_ctx = NULL;

    if (NULL == name) {
        return OPRT_INVALID_PARM;
    }

    if (NULL == data) {
        return OPRT_INVALID_PARM;
    }

    if (NULL == handle) {
        return OPRT_INVALID_PARM;
    }

    p_ctx = tal_malloc(sizeof(BUTTON_CTX_T));
    if (NULL == p_ctx) {
        PR_ERR("keyboard button malloc fail");
        return OPRT_MALLOC_FAILED;
    }
    memset(p_ctx, 0, sizeof(BUTTON_CTX_T));
    p_ctx->key_fd = -1;
    memcpy(&p_ctx->cfg, data, sizeof(BUTTON_CFG_T));
    strncpy(p_ctx->name, name, BUTTON_NAME_LEN - 1);
    p_ctx->name[BUTTON_NAME_LEN - 1] = '\0';
    // Store key_char in uppercase; fall back to name[0] if not set
    char kc = data->key_char ? data->key_char : name[0];
    p_ctx->key_char = (kc >= 'a' && kc <= 'z') ? kc - 'a' + 'A' : kc;
    p_ctx->termios_saved = 0;
    p_ctx->key_pressed = 0;
    p_ctx->last_press_time = 0;

    *handle = (DEVICE_BUTTON_HANDLE *)p_ctx;

    return OPRT_OK;
}

static void __button_delete(DEVICE_BUTTON_HANDLE handle)
{
    BUTTON_CTX_T *p_ctx = (BUTTON_CTX_T *)handle;

    if (NULL != p_ctx) {
        tal_free(p_ctx);
    }
}


/* Accept only the dedicated X5 gpio-keys device. Never grab a USB keyboard
 * or the camera button. The event number can change across boots. */
static int x5_key_open(void)
{
    glob_t nodes = {0};
    int result = -1;
    if (glob("/sys/class/input/event*/device/name", 0, NULL, &nodes) == 0) {
        for (size_t i = 0; i < nodes.gl_pathc; ++i) {
            unsigned index;
            char name[64] = {0}, path[64];
            FILE *file = fopen(nodes.gl_pathv[i], "r");
            if (!file) continue;
            int match = fgets(name, sizeof(name), file) && strcmp(name, "gpio-keys\n") == 0;
            fclose(file);
            if (!match || sscanf(nodes.gl_pathv[i], "/sys/class/input/event%u/", &index) != 1) continue;
            snprintf(path, sizeof(path), "/dev/input/event%u", index);
            int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
            if (fd < 0) continue;
            unsigned char keys[(KEY_MAX + 8) / 8] = {0};
            unsigned char expected[sizeof(keys)] = {0};
            expected[KEY_WAKEUP / 8] = 1u << (KEY_WAKEUP % 8);
            if (ioctl(fd, EVIOCGNAME(sizeof(name)), name) >= 0 && !strcmp(name, "gpio-keys") &&
                ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keys)), keys) >= 0 &&
                !memcmp(keys, expected, sizeof(keys)) && ioctl(fd, EVIOCGRAB, 1) == 0) {
                result = fd;
                PR_NOTICE("X5 KEY ready: %s", path);
                break;
            }
            close(fd);
        }
    }
    globfree(&nodes);
    if (result < 0) PR_WARN("X5 KEY unavailable; use the SSH keyboard or check gpio-keys permissions");
    return result;
}

/* Feed the real switch level into TuyaOpen's existing debounce/hold/double-click logic. */
static int x5_key_down(BUTTON_CTX_T *ctx)
{
    if (ctx->key_fd < 0) return 0;
    unsigned char state[KEY_WAKEUP / 8 + 1] = {0};
    if (ioctl(ctx->key_fd, EVIOCGKEY(sizeof(state)), state) < 0) {
        close(ctx->key_fd);
        ctx->key_fd = -1;
        PR_WARN("X5 KEY disconnected");
        return 0;
    }
    return (state[KEY_WAKEUP / 8] >> (KEY_WAKEUP % 8)) & 1;
}

static OPERATE_RET __tdd_button_create(TDL_BUTTON_OPRT_INFO *dev)
{
    BUTTON_CTX_T *p_ctx = (BUTTON_CTX_T *)dev->dev_handle;
    struct termios new_termios;

    PR_DEBUG("button %s create", p_ctx->name);

    if (p_ctx->key_fd < 0) p_ctx->key_fd = x5_key_open();

    // Save current terminal settings
    if (tcgetattr(STDIN_FILENO, &p_ctx->orig_termios) == 0) {
        p_ctx->termios_saved = 1;
        
        // Set new terminal attributes
        new_termios = p_ctx->orig_termios;
        
        // Disable canonical mode and echo, but keep ISIG to support signals like Ctrl-C
        new_termios.c_lflag &= ~(ICANON | ECHO);
        // Keep ISIG flag to make control keys like Ctrl-C, Ctrl-Z work normally
        new_termios.c_lflag |= ISIG;
        
        // Set to return immediately
        new_termios.c_cc[VMIN] = 0;
        new_termios.c_cc[VTIME] = 0;
        
        // Apply new terminal settings
        if (tcsetattr(STDIN_FILENO, TCSANOW, &new_termios) < 0) {
            PR_ERR("tcsetattr failed");
            p_ctx->termios_saved = 0;
        } else {
            PR_DEBUG("terminal set to raw mode for button %s", p_ctx->name);
        }
    } else {
        PR_WARN("tcgetattr failed, button detection may require Enter key");
    }

    return OPRT_OK;
}

static OPERATE_RET __tdd_button_delete(TDL_BUTTON_OPRT_INFO *dev)
{
    BUTTON_CTX_T *p_ctx = (BUTTON_CTX_T *)dev->dev_handle;

    PR_DEBUG("button %s delete", p_ctx->name);

    if (p_ctx->key_fd >= 0) {
        close(p_ctx->key_fd);
        p_ctx->key_fd = -1;
    }

    // Restore original terminal settings
    if (p_ctx->termios_saved) {
        if (tcsetattr(STDIN_FILENO, TCSANOW, &p_ctx->orig_termios) < 0) {
            PR_ERR("Failed to restore terminal settings");
        } else {
            PR_DEBUG("terminal restored for button %s", p_ctx->name);
        }
        p_ctx->termios_saved = 0;
    }

    return OPRT_OK;
}

static OPERATE_RET __tdd_button_read_value(TDL_BUTTON_OPRT_INFO *dev, uint8_t *value)
{
    if (!dev || !value || !dev->dev_handle) return OPRT_INVALID_PARM;
    BUTTON_CTX_T *p_ctx = (BUTTON_CTX_T *)dev->dev_handle;
    uint64_t now = tal_system_get_millisecond();
    if (now - p_ctx->last_press_time > 600) p_ctx->key_pressed = 0;

    /* A terminal has no key-up event. Keep its timeout separate from the
     * physical button, including when the app runs with stdin closed. */
    if (p_ctx->termios_saved) {
        char ch;
        while (read(STDIN_FILENO, &ch, 1) == 1) {
            if (ch >= 'a' && ch <= 'z') ch -= 'a' - 'A';
            if (ch == p_ctx->key_char) {
                p_ctx->key_pressed = 1;
                p_ctx->last_press_time = now;
            }
        }
    }
    *value = x5_key_down(p_ctx) || p_ctx->key_pressed;
    return OPRT_OK;
}

OPERATE_RET tdd_keyboard_button_register(char *name, BUTTON_CFG_T *cfg)
{
    OPERATE_RET rt = OPRT_OK;
    TDL_BUTTON_DEVICE_INFO_T device_info;

    TDL_BUTTON_CTRL_INFO ctrl_info = {0};
    memset(&ctrl_info, 0, sizeof(TDL_BUTTON_CTRL_INFO));
    ctrl_info.button_create = __tdd_button_create;
    ctrl_info.button_delete = __tdd_button_delete;
    ctrl_info.read_value = __tdd_button_read_value;

    DEVICE_BUTTON_HANDLE handle = NULL;
    TUYA_CALL_ERR_RETURN(__add_new_button(name, cfg, &handle));

    device_info.mode = cfg->mode;
    device_info.dev_handle = handle;
    rt = tdl_button_register(name, &ctrl_info, &device_info);
    if (OPRT_OK != rt) {
        PR_ERR("tdl button register err");
        __button_delete(handle);
        return rt;
    }

    return rt;
}
