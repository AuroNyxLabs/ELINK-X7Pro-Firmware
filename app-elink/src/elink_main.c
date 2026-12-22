/* elink_main.c - ELINK X7 客户端的 FreeInk ELF 应用入口。
 *
 * 设备端的一次完整日常流程：
 *   boot -> 采集生词 -> 做成卡片 -> FSRS-5 调度 -> 渲染主页 -> 刷屏。
 * 业务逻辑全部来自 ELINK 的 x7_app / x7_study / x7_fsrs / x7_refresh / x7_sync，
 * 这里只做编排，并把渲染结果画到宿主的帧缓冲上。
 *
 * 真实硬件边界：墨水屏面板、麦克风、TLS 都还没有在真机上验证过，
 * 所以本文件只通过宿主 ABI（bobo_*）画到系统帧缓冲，不碰寄存器或真实面板。
 */
#include "bobo_app.h"
#include "x7_app.h"

#include <string.h>

/* x7_app_t 约 317 KiB（x7_study_pack_t 独占 231 KiB），
 * 放 .bss 而不是栈上：加载器按 .bss 分配，应用栈放不下。 */
static x7_app_t g_app;

/* 把 x7_app_screen_t.body 里用 '\n' 分隔的行逐行画出来。 */
static void draw_body(int x, int y, int width, int bottom, const char *body)
{
    const int line_h = bobo_line_height(BOBO_FONT_BODY) + 6;
    int row = y;
    const char *p = body;

    while (*p && row + line_h <= bottom) {
        const char *nl = strchr(p, '\n');
        size_t n = nl ? (size_t)(nl - p) : strlen(p);
        if (n && n < (size_t)width) {
            char line[128];
            if (n >= sizeof(line)) {
                n = sizeof(line) - 1;
            }
            memcpy(line, p, n);
            line[n] = '\0';
            bobo_draw_text(BOBO_FONT_BODY, x, row, line, true, false);
        }
        row += line_h;
        if (!nl) {
            break;
        }
        p = nl + 1;
    }
}

/* 采集一段文本 -> 生词 -> 做成卡片 -> 走一次 FSRS-5 调度。
 *
 * 这一步不是装饰：x7_fsrs 的遗忘曲线要用 exp/pow，如果产物里没有任何路径
 * 调到它，链接器会把整套调度器当死代码丢掉（-Wl,--gc-sections），
 * 编译出来的 app.elf 就不含 ELINK 最重要的复习算法。
 * 宿主 ABI 不导出任何数学函数（bobo_app.h:510-513），所以应用自带 newlib 的 libm。 */
static void run_one_review(uint32_t now_min)
{
    (void)x7_app_capture_text(&g_app, "E-Ink 墨水屏 只在刷新时耗电", "input");

    const int card = x7_study_make_card(&g_app.study, "card-1", "E-Ink 墨水屏",
                                        "只在刷新时耗电", "device", -1, -1, now_min);
    if (card >= 0) {
        (void)x7_app_review(&g_app, card, X7_FSRS_RATING_GOOD, now_min);
    }
}

int main(int argc, char *argv[])
{
    char err[128];

    (void)argc;
    err[0] = '\0';
    bobo_log("elink-x7: boot, argv1=%s", (argc > 1 && argv[1]) ? argv[1] : "-");

    /* 真实时钟应由宿主提供（bobo_time / bobo_tz_offset），这里先用一个固定时刻，
     * 这样离线编译出的产物行为是可复现的。 */
    const uint32_t now_min = 9u * 60u;

    if (x7_app_boot(&g_app, 0, 0, now_min, err, sizeof(err)) != 0) {
        bobo_log("elink-x7: boot failed: %s", err);
        return 1;
    }

    run_one_review(now_min);

    const x7_app_screen_t *view = x7_app_show(&g_app, X7_APP_VIEW_HOME);
    if (!view) {
        bobo_log("elink-x7: no view");
        return 1;
    }

    const int w = bobo_screen_width();
    const int h = bobo_screen_height();
    bobo_clear();
    const int top = bobo_draw_header("ELINK") + 16;
    bobo_draw_text(BOBO_FONT_TITLE, 24, top, view->title, true, true);
    draw_body(24, top + 48, w - 48, h - 80, view->body);
    bobo_refresh(BOBO_REFRESH_FULL);

    bobo_log("elink-x7: rendered %zu items, %zu pending ops", view->item_count, x7_app_pending(&g_app));
    return 0;
}
