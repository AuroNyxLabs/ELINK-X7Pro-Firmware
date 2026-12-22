/* elink_newlib_errno.c - newlib 的 errno 槽位。
 *
 * 应用链入 newlib 的 libm（exp/pow/log，FSRS-5 遗忘曲线要用），
 * newlib 的数学包装函数会写 errno，而 FreeInk 宿主 ABI 不导出 errno
 * （host_symbols.json 里没有 errno 这一项）。
 * 这里按 newlib 自己的 errno.c 的做法提供这个变量：
 * 应用不读 errno，宿主也看不到它（编译带 -fvisibility=hidden）。
 */
int __errno;
