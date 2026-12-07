// See i18n.h. Terms follow each console language's own system wording (HOME Menu / HOME 菜单 /
// HOMEメニュー, console / 主机 / 本体, ...). Text wraps by itself: '\n' only between paragraphs and
// before lines that start with a button glyph.
#include <string.h>
#include "i18n.h"

#define BTN_A "\xee\x83\xa0"
#define BTN_X "\xee\x83\xa2"

static const char *const EN[T_COUNT] = {
    [T_APP] = "2on1 UI Installer",
    [T_TITLE_PARTS] = "Choose What to Install",
    [T_TITLE_BACKUPS] = "Restore a Backup",
    [T_MAIN_INSTALL] = "Install 2on1 UI",
    [T_MAIN_RESTORE] = "Restore a backup",
    [T_MAIN_REMOVE] = "Remove 2on1",
    [T_HELP_INSTALL] = "Builds 2on1 UI from this console's own system files and installs it. Choose the screens you want; the rest stay stock.\n\n"
                       "No system file is changed: Atmosph\xc3\xa8re loads the new files from the SD card at boot. The files installed now are backed up first.",
    [T_HELP_RESTORE] = "Puts back the files saved before an install or a removal.\n\nBackups live in sdmc:/switch/2on1/backups. You can delete old ones there with " BTN_X ".",
    [T_HELP_REMOVE] = "Removes every 2on1 file so HOME looks stock again.\n\nThe files are backed up first.",
    [T_ABOUT] = "Bringing the Switch 2 look to your Switch: a fan project, made just for fun. Not affiliated with Nintendo; use at your own risk.\n\n"
                "Everything lives on the SD card and Atmosph\xc3\xa8re loads it at boot. No system file is touched: remove it and your console is exactly as before.\n\n"
                "Please don\'t mix it with NXThemes Installer or other theme tools, as they change the same files. Remove one before using another.\n\n"
                "Works with both light and dark themes.\nMIT licence \xc2\xb7 github.com/natsumecy/2on1-ui",
    [T_HINT_ABOUT] = "About", [T_HINT_OPEN] = "Open", [T_HINT_EXIT] = "Exit", [T_HINT_BACK] = "Back",
    [T_HINT_INSTALL] = "Install", [T_HINT_CHOOSE] = "Choose", [T_HINT_DETAILS] = "Details", [T_HINT_DELETE] = "Delete",
    [T_HINT_RESTORE] = "Restore", [T_HINT_LANGUAGE] = "Language", [T_HINT_SELECT] = "Select",
    [T_ST_SYSTEM] = "System version", [T_ST_2ON1] = "2on1 UI", [T_ST_BACKUPS] = "Backups",
    [T_ST_NOT_INSTALLED] = "Not installed", [T_ST_INSTALLED] = "Installed", [T_ST_OTHER] = "Another version",
    [T_ST_UNTESTED] = "  (untested)",
    [T_PN_BASE] = "System palette", [T_PN_HOME] = "HOME Menu", [T_PN_LOCK] = "Lock screen",
    [T_PN_SETTINGS] = "System Settings", [T_PN_USER] = "User page", [T_PN_QUICK] = "Quick settings",
    [T_PN_NOTIFY] = "Notifications", [T_PN_POWER] = "Power menu and overlays", [T_PN_CONTROLLER] = "Controllers",
    [T_PN_ALBUM] = "Album", [T_PN_KEYBOARD] = "Keyboard", [T_PN_USERSEL] = "User select and PIN",
    [T_PN_OTHER] = "Other system screens", [T_PN_SND_HOME] = "HOME sounds", [T_PN_SND_USER] = "User page sounds",
    [T_PN_SND_OVERLAY] = "Overlay sounds", [T_PN_ICONS] = "Icons and animations", [T_PN_HUD] = "Clock and battery digits",
    [T_PH_BASE] = "",
    [T_PH_HOME] = "The HOME Menu: software, the navigation buttons, All Software, news, the options menu, virtual game cards and HOME's other small screens (gifts, data transfer, ...).",
    [T_PH_LOCK] = "The lock screen: clock, battery and news.",
    [T_PH_SETTINGS] = "System Settings.",
    [T_PH_USER] = "Your user page: friends, profile and the user settings.",
    [T_PH_QUICK] = "The quick settings menu (hold HOME).",
    [T_PH_NOTIFY] = "The notification pop-ups.",
    [T_PH_POWER] = "The power menu (hold POWER) and the overlay's other screens.",
    [T_PH_CONTROLLER] = "The controller screens (grip and order, find controllers, ...).",
    [T_PH_ALBUM] = "The Album and the screenshot editor.",
    [T_PH_KEYBOARD] = "The on-screen keyboards.",
    [T_PH_USERSEL] = "Choosing a user, and the parental controls PIN entry.",
    [T_PH_OTHER] = "amiibo settings, data management, error screens, network connection, first-time setup and Mii Maker.",
    [T_PH_SND_HOME] = "The sounds of HOME and the Wi-Fi settings screen, made from your own Switch 2 files and matched to the loudness of the console's sounds.",
    [T_PH_SND_USER] = "The user page's sounds, made from your own Switch 2 files.",
    [T_PH_SND_OVERLAY] = "Notification and quick settings sounds, made from your own Switch 2 files.",
    [T_PH_ICONS] = "The Switch 2's navigation icons with their press animations, the online service mark, game card and screen header icons, drawn from your own Switch 2 files.\n\nThey go on the screens chosen above.",
    [T_PH_HUD] = "The clock and battery digits of HOME, the lock screen, quick settings and the controller screens in the Switch 2's HUD font, drawn from your own Switch 2 files.\n\nThey go on the screens chosen above.",
    [T_ROW_INSTALL] = "Install", [T_NS2_FILES] = "Switch 2 files", [T_NS2_ATTENTION] = "Needs attention",
    [T_NS2_IN_FOLDER] = "Files in sdmc:/switch/2on1/ns2:",
    [T_NS2_HUD_FONT] = "HUD font", [T_NS2_LAYOUT] = "HOME layout", [T_NS2_SYS_SND] = "System sounds",
    [T_NS2_OVL_SND] = "Overlay sounds", [T_NS2_OK] = "OK", [T_NS2_TEX_MISSING] = "%d textures missing",
    [T_NS2_SND_MISSING] = "%d sounds missing",
    [T_NS2_INTRO] = "The Switch 2 parts appear once all four files from your own Switch 2 are in sdmc:/switch/2on1/ns2 and pass the check.\n",
    [T_NS2_OUTRO] = "\n\nFix the files marked above, then open this app again.",
    [T_NS2_LINE] = "\n%s: %s",
    [T_PANE_INSTALL] = "Install", [T_PANE_EVERY] = "Every screen", [T_PANE_SOME] = "%d of 12 screens",
    [T_PANE_SOUNDS_ONLY] = "Sounds only", [T_PANE_NOTHING] = "Nothing is chosen yet.",
    [T_PANE_TEXT] = "%s%s.\n\nScreens not chosen stay (or go back to) stock. The files installed now are backed up first.",
    [T_PANE_WITH_LOOK_SOUNDS] = ", the Switch 2 look and the sounds", [T_PANE_WITH_LOOK] = " with the Switch 2 look",
    [T_PANE_AND_SOUNDS] = " and the sounds",
    [T_BK_NONE] = "No backups", [T_BK_NONE_HELP] = "An install or a removal makes one.",
    [T_BK_HELP] = "The 2on1 files that were on the SD card just before this time.\n\n" BTN_A "  Restore: put them back (the console restarts).\n" BTN_X "  Delete: remove this backup from the SD card.",
    [T_BK_MADE_ON] = "Made on system version", [T_BK_NOT_RECORDED] = "Not recorded",
    [T_BK_NOW_RUNS] = "This console now runs %s.", [T_BK_OLDER_APP] = "Made by an older installer version.",
    [T_BTN_CANCEL] = "Cancel", [T_BTN_INSTALL] = "Install", [T_BTN_REMOVE] = "Remove", [T_BTN_RESTORE] = "Restore",
    [T_BTN_DELETE] = "Delete", [T_BTN_RESTART] = "Restart", [T_BTN_CLOSE] = "Close", [T_BTN_OK] = "OK",
    [T_CHOOSE_SCREEN] = "Choose at least one screen.",
    [T_CHOOSE_SCREEN_PRO] = "The Switch 2 icons and digits go on the screens you choose: choose at least one screen.",
    [T_CF_BUILD] = "%s%s will be built from this console's system files and installed.",
    [T_CF_ALL] = "2on1 UI", [T_CF_SOME] = "%d of the 12 screens of 2on1 UI", [T_CF_SOUNDS] = "The Switch 2 sounds",
    [T_CF_WITH_LOOK_SOUNDS] = " with the Switch 2 look and sounds", [T_CF_WITH_LOOK] = " with the Switch 2 look",
    [T_CF_AND_SOUNDS] = " and the sounds",
    [T_CF_NONE] = "No theme files are in the way.",
    [T_CF_BASIC] = "The 2on1 files installed now are backed up first.",
    [T_CF_OTHER] = "Files from another tool (or another 2on1 version) are at the paths 2on1 uses. They are replaced and kept in a backup: restore it to get them back. Other files are left alone.",
    [T_CF_RESTARTS] = "The console restarts afterwards.",
    [T_CF_REMOVE] = "Every 2on1 file in atmosphere/contents is removed, so HOME looks stock again.\n\nThey are backed up first. The console restarts afterwards.",
    [T_CF_RESTORE] = "The 2on1 files installed now are replaced by the files of the backup from %s.%s\n\nThe console restarts afterwards.",
    [T_CF_RESTORE_UNKNOWN] = "\n\nThis backup does not say which system version it was made on. Restore it only if it is from %s.",
    [T_CF_RESTORE_OTHER] = "\n\nThis backup was made on system %s, this console now runs %s. Files made for another version can stop HOME from starting.",
    [T_CF_DELETE] = "The backup from %s is deleted from the SD card. The files installed now are not changed.",
    [T_DELETE_FAILED] = "Could not delete the backup:\n%s",
    [T_PR_INSTALLING] = "Installing", [T_PR_REMOVING] = "Removing 2on1", [T_PR_RESTORING] = "Restoring",
    [T_PR_PREPARING] = "Preparing", [T_PR_ICONS] = "drawing the Switch 2 icons", [T_PR_KEYS] = "Reading the system keys...",
    [T_PR_NS2] = "Checking sdmc:/switch/2on1/ns2...", [T_PR_WAIT] = "Please wait. Do not turn the console off.",
    [T_DONE_INSTALL] = "2on1 UI is installed.", [T_DONE_REMOVE] = "2on1 has been removed.",
    [T_DONE_RESTORE] = "The backup has been restored.",
    [T_DONE_RESTART] = "Restart the console so HOME loads the new files.",
    [T_DONE_BACKUP] = "\n\nBackup of the previous files:\nsdmc:/switch/2on1/backups/%s",
    [T_ERR_SOUNDS] = "Cannot read the Switch 2 sound files.", [T_ERR_LAYOUT] = "Cannot read the Switch 2 layout file.",
    [T_ERR_FONT] = "Cannot read the Switch 2 font file.", [T_ERR_NO_PACK] = "The data pack is missing from this app.",
    [T_ERR_BAD_PACK] = "The data pack is damaged.", [T_ERR_STORAGE] = "Cannot open the system storage.",
    [T_ERR_KEYS] = "Could not read this console's keys. Run Lockpick_RCM once, then start this app again.",
    [T_ERR_STOCK] = "This console's system files (version %s) differ from the data pack in %d file(s):\n%s\n\nThis system version is not supported yet. Nothing was changed.",
    [T_LANG_TITLE] = "Language", [T_LANG_AUTO] = "Same as the console (%s)",
    [T_DISCLAIMER] = "Welcome to 2on1 UI!\n\n"
                     "This is a fan project, made just for fun. It isn\'t made or supported by Nintendo.\n\n"
                     "Everything goes on the SD card and no system file is touched. A backup is made before every install, so you can always go back. Still, you use it at your own risk.\n\n"
                     "No Nintendo files are included: the Switch 2 parts are made from files on your own consoles.",
    [T_BTN_AGREE] = "Agree and start", [T_BTN_QUIT] = "Quit",
    [T_MOVED] = "2on1's folder has moved.\n\nIt was at sdmc:/2on1 and is now at sdmc:/switch/2on1, together with your backups and settings, to keep the root of the SD card tidy. Nothing else changed.",
    [T_MOVED_PART] = "2on1's folder has moved to sdmc:/switch/2on1.\n\nSome items in the old folder, sdmc:/2on1, have the same name as items already in the new one, so they were left where they were. Nothing was overwritten. You can check them and delete the old folder.",
};

static const char *const ZH[T_COUNT] = {
    [T_APP] = "2on1 UI 安装器",
    [T_TITLE_PARTS] = "选择要安装的内容",
    [T_TITLE_BACKUPS] = "恢复备份",
    [T_MAIN_INSTALL] = "安装 2on1 UI",
    [T_MAIN_RESTORE] = "恢复备份",
    [T_MAIN_REMOVE] = "删除 2on1",
    [T_HELP_INSTALL] = "用这台主机自己的系统文件生成 2on1 UI 并安装。可以选择要替换的界面，其余界面保持原样。\n\n"
                       "不会修改任何系统文件：新文件放在 SD 卡上，由 Atmosph\xc3\xa8re 在启动时加载。当前安装的文件会先备份。",
    [T_HELP_RESTORE] = "放回安装或删除前保存的文件。\n\n备份保存在 sdmc:/switch/2on1/backups，可以在那里按 " BTN_X " 删除旧的备份。",
    [T_HELP_REMOVE] = "删除全部 2on1 文件，让 HOME 菜单恢复原样。\n\n这些文件会先备份。",
    [T_ABOUT] = "把 Switch 2 的界面带到你的 Switch 上，一个爱好者出于兴趣做的小项目。与任天堂无关，使用风险自负。\n\n"
                "所有文件都放在 SD 卡上，由 Atmosph\xc3\xa8re 在开机时加载，不碰任何系统文件。删掉后，主机就和原来一模一样。\n\n"
                "请不要和 NXThemes Installer 等主题工具混用，它们改的是同一批文件。换用别的工具前，先把当前的删掉。\n\n"
                "浅色、深色主题都完整支持。\nMIT 许可证 \xc2\xb7 github.com/natsumecy/2on1-ui",
    [T_HINT_ABOUT] = "关于", [T_HINT_OPEN] = "打开", [T_HINT_EXIT] = "退出", [T_HINT_BACK] = "返回",
    [T_HINT_INSTALL] = "安装", [T_HINT_CHOOSE] = "选择", [T_HINT_DETAILS] = "详情", [T_HINT_DELETE] = "删除",
    [T_HINT_RESTORE] = "恢复", [T_HINT_LANGUAGE] = "语言", [T_HINT_SELECT] = "确定",
    [T_ST_SYSTEM] = "系统版本", [T_ST_2ON1] = "2on1 UI", [T_ST_BACKUPS] = "备份",
    [T_ST_NOT_INSTALLED] = "未安装", [T_ST_INSTALLED] = "已安装", [T_ST_OTHER] = "其他版本",
    [T_ST_UNTESTED] = "（未测试）",
    [T_PN_BASE] = "系统配色", [T_PN_HOME] = "HOME 菜单", [T_PN_LOCK] = "锁屏画面",
    [T_PN_SETTINGS] = "系统设置", [T_PN_USER] = "用户页面", [T_PN_QUICK] = "快捷设置",
    [T_PN_NOTIFY] = "通知", [T_PN_POWER] = "电源菜单和浮层", [T_PN_CONTROLLER] = "手柄",
    [T_PN_ALBUM] = "相册", [T_PN_KEYBOARD] = "键盘", [T_PN_USERSEL] = "选择用户和密码",
    [T_PN_OTHER] = "其他系统画面", [T_PN_SND_HOME] = "HOME 音效", [T_PN_SND_USER] = "用户页面音效",
    [T_PN_SND_OVERLAY] = "浮层音效", [T_PN_ICONS] = "图标和动画", [T_PN_HUD] = "时钟和电量数字",
    [T_PH_BASE] = "",
    [T_PH_HOME] = "HOME 菜单：软件、导航按钮、全部软件、新闻、选项菜单、虚拟游戏卡，以及 HOME 的其他小画面（礼物、数据转移等）。",
    [T_PH_LOCK] = "锁屏画面：时钟、电量和新闻。",
    [T_PH_SETTINGS] = "系统设置。",
    [T_PH_USER] = "你的用户页面：好友、个人资料和用户设置。",
    [T_PH_QUICK] = "快捷设置菜单（长按 HOME 键）。",
    [T_PH_NOTIFY] = "弹出的通知。",
    [T_PH_POWER] = "电源菜单（长按电源键）和浮层的其他画面。",
    [T_PH_CONTROLLER] = "手柄相关画面（握法和顺序、寻找手柄等）。",
    [T_PH_ALBUM] = "相册和截图编辑。",
    [T_PH_KEYBOARD] = "屏幕键盘。",
    [T_PH_USERSEL] = "选择用户，以及家长控制的密码输入。",
    [T_PH_OTHER] = "amiibo 设置、数据管理、错误画面、网络连接、初始设置和 Mii 制作。",
    [T_PH_SND_HOME] = "HOME 和 Wi-Fi 设置界面的音效，用你自己的 Switch 2 文件制作，并按主机原有音效的响度校准。",
    [T_PH_SND_USER] = "用户页面的音效，用你自己的 Switch 2 文件制作。",
    [T_PH_SND_OVERLAY] = "通知和快捷设置的音效，用你自己的 Switch 2 文件制作。",
    [T_PH_ICONS] = "Switch 2 的导航图标及其按下动画、在线服务标志、游戏卡和画面标题图标，用你自己的 Switch 2 文件绘制。\n\n用在上面选中的界面上。",
    [T_PH_HUD] = "HOME、锁屏画面、快捷设置和手柄画面的时钟与电量数字，使用 Switch 2 的 HUD 字体，用你自己的 Switch 2 文件绘制。\n\n用在上面选中的界面上。",
    [T_ROW_INSTALL] = "安装", [T_NS2_FILES] = "Switch 2 文件", [T_NS2_ATTENTION] = "需要处理",
    [T_NS2_IN_FOLDER] = "sdmc:/switch/2on1/ns2 中的文件：",
    [T_NS2_HUD_FONT] = "HUD 字体", [T_NS2_LAYOUT] = "HOME 布局", [T_NS2_SYS_SND] = "系统音效",
    [T_NS2_OVL_SND] = "浮层音效", [T_NS2_OK] = "正常", [T_NS2_TEX_MISSING] = "缺少 %d 个贴图",
    [T_NS2_SND_MISSING] = "缺少 %d 个音效",
    [T_NS2_INTRO] = "把你自己 Switch 2 的四个文件放进 sdmc:/switch/2on1/ns2 并通过检查后，才会出现 Switch 2 相关选项。\n",
    [T_NS2_OUTRO] = "\n\n修好上面标出的文件后，重新打开本软件。",
    [T_NS2_LINE] = "\n%s：%s",
    [T_PANE_INSTALL] = "安装", [T_PANE_EVERY] = "全部界面", [T_PANE_SOME] = "12 个界面中的 %d 个",
    [T_PANE_SOUNDS_ONLY] = "仅音效", [T_PANE_NOTHING] = "还没有选择任何内容。",
    [T_PANE_TEXT] = "%s%s。\n\n未选择的界面保持（或恢复为）原样。当前安装的文件会先备份。",
    [T_PANE_WITH_LOOK_SOUNDS] = "，以及 Switch 2 外观和音效", [T_PANE_WITH_LOOK] = "，含 Switch 2 外观",
    [T_PANE_AND_SOUNDS] = "以及音效",
    [T_BK_NONE] = "没有备份", [T_BK_NONE_HELP] = "安装或删除时会自动生成备份。",
    [T_BK_HELP] = "这个时间之前 SD 卡上的 2on1 文件。\n\n" BTN_A "  恢复：放回这些文件（主机会重新启动）。\n" BTN_X "  删除：从 SD 卡上删除这个备份。",
    [T_BK_MADE_ON] = "制作时的系统版本", [T_BK_NOT_RECORDED] = "未记录",
    [T_BK_NOW_RUNS] = "这台主机现在是 %s。", [T_BK_OLDER_APP] = "由旧版安装器制作。",
    [T_BTN_CANCEL] = "取消", [T_BTN_INSTALL] = "安装", [T_BTN_REMOVE] = "删除", [T_BTN_RESTORE] = "恢复",
    [T_BTN_DELETE] = "删除", [T_BTN_RESTART] = "重新启动", [T_BTN_CLOSE] = "关闭", [T_BTN_OK] = "确定",
    [T_CHOOSE_SCREEN] = "请至少选择一个界面。",
    [T_CHOOSE_SCREEN_PRO] = "Switch 2 图标和数字会用在你选择的界面上，请至少选择一个界面。",
    [T_CF_BUILD] = "将用这台主机的系统文件生成并安装%s%s。",
    [T_CF_ALL] = " 2on1 UI", [T_CF_SOME] = " 2on1 UI 的 %d 个界面（共 12 个）", [T_CF_SOUNDS] = " Switch 2 音效",
    [T_CF_WITH_LOOK_SOUNDS] = "（含 Switch 2 外观和音效）", [T_CF_WITH_LOOK] = "（含 Switch 2 外观）",
    [T_CF_AND_SOUNDS] = "及音效",
    [T_CF_NONE] = "目前没有其他主题文件。",
    [T_CF_BASIC] = "当前安装的 2on1 文件会先备份。",
    [T_CF_OTHER] = "2on1 要用的路径上已有其他工具（或其他版本 2on1）的文件。这些文件会被替换，并保存在备份中，恢复备份即可找回。其他文件不受影响。",
    [T_CF_RESTARTS] = "完成后主机会重新启动。",
    [T_CF_REMOVE] = "将删除 atmosphere/contents 中的全部 2on1 文件，让 HOME 菜单恢复原样。\n\n这些文件会先备份。完成后主机会重新启动。",
    [T_CF_RESTORE] = "当前安装的 2on1 文件将被 %s 的备份替换。%s\n\n完成后主机会重新启动。",
    [T_CF_RESTORE_UNKNOWN] = "\n\n这个备份没有记录制作时的系统版本。只有确定它是在 %s 下制作的才恢复。",
    [T_CF_RESTORE_OTHER] = "\n\n这个备份制作于系统 %s，这台主机现在是 %s。为其他版本制作的文件可能导致 HOME 菜单无法启动。",
    [T_CF_DELETE] = "将从 SD 卡上删除 %s 的备份。当前安装的文件不受影响。",
    [T_DELETE_FAILED] = "无法删除备份：\n%s",
    [T_PR_INSTALLING] = "正在安装", [T_PR_REMOVING] = "正在删除 2on1", [T_PR_RESTORING] = "正在恢复",
    [T_PR_PREPARING] = "正在准备", [T_PR_ICONS] = "正在绘制 Switch 2 图标", [T_PR_KEYS] = "正在读取系统密钥……",
    [T_PR_NS2] = "正在检查 sdmc:/switch/2on1/ns2……", [T_PR_WAIT] = "请稍候，不要关闭主机。",
    [T_DONE_INSTALL] = "2on1 UI 已安装。", [T_DONE_REMOVE] = "2on1 已删除。",
    [T_DONE_RESTORE] = "备份已恢复。",
    [T_DONE_RESTART] = "请重新启动主机，让 HOME 菜单加载新文件。",
    [T_DONE_BACKUP] = "\n\n原有文件的备份：\nsdmc:/switch/2on1/backups/%s",
    [T_ERR_SOUNDS] = "无法读取 Switch 2 音效文件。", [T_ERR_LAYOUT] = "无法读取 Switch 2 布局文件。",
    [T_ERR_FONT] = "无法读取 Switch 2 字体文件。", [T_ERR_NO_PACK] = "本软件缺少数据包。",
    [T_ERR_BAD_PACK] = "数据包已损坏。", [T_ERR_STORAGE] = "无法打开系统存储空间。",
    [T_ERR_KEYS] = "无法读取这台主机的密钥。请先运行一次 Lockpick_RCM，再重新打开本软件。",
    [T_ERR_STOCK] = "这台主机的系统文件（版本 %s）有 %d 个与数据包不一致：\n%s\n\n暂不支持这个系统版本。没有做任何改动。",
    [T_LANG_TITLE] = "语言", [T_LANG_AUTO] = "跟随主机（%s）",
    [T_DISCLAIMER] = "欢迎使用 2on1 UI！\n\n"
                     "这是一个爱好者出于兴趣做的项目，并非任天堂出品，也没有任天堂的支持。\n\n"
                     "所有文件都放在 SD 卡上，不碰任何系统文件；每次安装前都会先备份，随时可以恢复。不过，使用风险还是需要你自己承担。\n\n"
                     "软件里没有任何任天堂的文件，Switch 2 的部分只用你自己主机里的文件生成。",
    [T_BTN_AGREE] = "同意并开始", [T_BTN_QUIT] = "退出",
    [T_MOVED] = "2on1 的文件夹搬家了。\n\n原来在 sdmc:/2on1，现在连同备份和设置一起移到了 sdmc:/switch/2on1，让 SD 卡根目录更清爽。其他一切照旧。",
    [T_MOVED_PART] = "2on1 的文件夹已移到 sdmc:/switch/2on1。\n\n旧文件夹 sdmc:/2on1 里有些项目和新文件夹里的同名，所以留在了原处，没有覆盖任何东西。你可以检查一下，再删掉旧文件夹。",
};

static const char *const JA[T_COUNT] = {
    [T_APP] = "2on1 UI インストーラー",
    [T_TITLE_PARTS] = "インストールする内容を選ぶ",
    [T_TITLE_BACKUPS] = "バックアップを復元",
    [T_MAIN_INSTALL] = "2on1 UI をインストール",
    [T_MAIN_RESTORE] = "バックアップを復元",
    [T_MAIN_REMOVE] = "2on1 を削除",
    [T_HELP_INSTALL] = "この本体のシステムファイルから 2on1 UI を作ってインストールします。選ばなかった画面は元のままです。\n\n"
                       "システムファイルは変更しません。ファイルは SDカードに置かれ、起動時に Atmosph\xc3\xa8re が読み込みます。今のファイルは先にバックアップされます。",
    [T_HELP_RESTORE] = "インストールや削除の前に保存したファイルを元に戻します。\n\nバックアップは sdmc:/switch/2on1/backups にあります。古いものはそこで " BTN_X " で削除できます。",
    [T_HELP_REMOVE] = "2on1 のファイルをすべて削除し、HOMEメニューを元に戻します。\n\nファイルは先にバックアップされます。",
    [T_ABOUT] = "Switch 2 の画面を、あなたの Switch に。ファンが趣味で作っている小さなプロジェクトです。任天堂とは関係がなく、ご利用は自己責任でお願いします。\n\n"
                "ファイルはすべて SDカードにあり、起動時に Atmosph\xc3\xa8re が読み込みます。システムファイルには手を触れないので、削除すれば本体は元どおりです。\n\n"
                "NXThemes Installer などのテーマツールとは同じファイルを変更するため、併用しないでください。別のツールを使う前に、今のテーマを削除してください。\n\n"
                "ライトテーマにもダークテーマにも対応しています。\nMIT ライセンス \xc2\xb7 github.com/natsumecy/2on1-ui",
    [T_HINT_ABOUT] = "情報", [T_HINT_OPEN] = "開く", [T_HINT_EXIT] = "終了", [T_HINT_BACK] = "戻る",
    [T_HINT_INSTALL] = "インストール", [T_HINT_CHOOSE] = "選ぶ", [T_HINT_DETAILS] = "詳細", [T_HINT_DELETE] = "削除",
    [T_HINT_RESTORE] = "復元", [T_HINT_LANGUAGE] = "言語", [T_HINT_SELECT] = "決定",
    [T_ST_SYSTEM] = "システムバージョン", [T_ST_2ON1] = "2on1 UI", [T_ST_BACKUPS] = "バックアップ",
    [T_ST_NOT_INSTALLED] = "未インストール", [T_ST_INSTALLED] = "インストール済み", [T_ST_OTHER] = "別のバージョン",
    [T_ST_UNTESTED] = "（未検証）",
    [T_PN_BASE] = "システムの配色", [T_PN_HOME] = "HOMEメニュー", [T_PN_LOCK] = "ロック画面",
    [T_PN_SETTINGS] = "設定", [T_PN_USER] = "ユーザーページ", [T_PN_QUICK] = "クイック設定",
    [T_PN_NOTIFY] = "通知", [T_PN_POWER] = "電源メニューとオーバーレイ", [T_PN_CONTROLLER] = "コントローラー",
    [T_PN_ALBUM] = "アルバム", [T_PN_KEYBOARD] = "キーボード", [T_PN_USERSEL] = "ユーザー選択と暗証番号",
    [T_PN_OTHER] = "その他のシステム画面", [T_PN_SND_HOME] = "HOMEのサウンド", [T_PN_SND_USER] = "ユーザーページのサウンド",
    [T_PN_SND_OVERLAY] = "オーバーレイのサウンド", [T_PN_ICONS] = "アイコンとアニメーション", [T_PN_HUD] = "時計とバッテリーの数字",
    [T_PH_BASE] = "",
    [T_PH_HOME] = "HOMEメニュー：ソフト、ナビゲーションボタン、すべてのソフト、ニュース、オプションメニュー、バーチャルゲームカード、HOMEのその他の小さな画面（プレゼント、データ引っ越しなど）。",
    [T_PH_LOCK] = "ロック画面：時計、バッテリー、ニュース。",
    [T_PH_SETTINGS] = "設定。",
    [T_PH_USER] = "ユーザーページ：フレンド、プロフィール、ユーザー設定。",
    [T_PH_QUICK] = "クイック設定（HOMEボタン長押し）。",
    [T_PH_NOTIFY] = "通知のポップアップ。",
    [T_PH_POWER] = "電源メニュー（POWERボタン長押し）とオーバーレイのその他の画面。",
    [T_PH_CONTROLLER] = "コントローラーの画面（持ちかた/順番を変える、コントローラーを探すなど）。",
    [T_PH_ALBUM] = "アルバムとスクリーンショットの編集。",
    [T_PH_KEYBOARD] = "ソフトウェアキーボード。",
    [T_PH_USERSEL] = "ユーザーの選択と、みまもり設定の暗証番号入力。",
    [T_PH_OTHER] = "amiibo設定、データ管理、エラー画面、インターネット接続、初期設定、Miiの作成。",
    [T_PH_SND_HOME] = "HOMEとWi-Fi設定画面のサウンド。あなたの Switch 2 のファイルから作り、本体のサウンドの音量に合わせます。",
    [T_PH_SND_USER] = "ユーザーページのサウンド。あなたの Switch 2 のファイルから作ります。",
    [T_PH_SND_OVERLAY] = "通知とクイック設定のサウンド。あなたの Switch 2 のファイルから作ります。",
    [T_PH_ICONS] = "Switch 2 のナビゲーションアイコンと押したときのアニメーション、オンラインサービスのマーク、ゲームカードと画面見出しのアイコン。あなたの Switch 2 のファイルから描きます。\n\n上で選んだ画面に使われます。",
    [T_PH_HUD] = "HOME、ロック画面、クイック設定、コントローラー画面の時計とバッテリーの数字を、Switch 2 の HUD フォントで。あなたの Switch 2 のファイルから描きます。\n\n上で選んだ画面に使われます。",
    [T_ROW_INSTALL] = "インストール", [T_NS2_FILES] = "Switch 2 のファイル", [T_NS2_ATTENTION] = "要確認",
    [T_NS2_IN_FOLDER] = "sdmc:/switch/2on1/ns2 のファイル：",
    [T_NS2_HUD_FONT] = "HUD フォント", [T_NS2_LAYOUT] = "HOME レイアウト", [T_NS2_SYS_SND] = "システムのサウンド",
    [T_NS2_OVL_SND] = "オーバーレイのサウンド", [T_NS2_OK] = "OK", [T_NS2_TEX_MISSING] = "テクスチャ %d 個が不足",
    [T_NS2_SND_MISSING] = "サウンド %d 個が不足",
    [T_NS2_INTRO] = "あなたの Switch 2 の 4 つのファイルを sdmc:/switch/2on1/ns2 に置き、チェックを通ると Switch 2 の項目が表示されます。\n",
    [T_NS2_OUTRO] = "\n\n上の問題のあるファイルを直してから、このソフトを開き直してください。",
    [T_NS2_LINE] = "\n%s：%s",
    [T_PANE_INSTALL] = "インストール", [T_PANE_EVERY] = "すべての画面", [T_PANE_SOME] = "12 画面中 %d 画面",
    [T_PANE_SOUNDS_ONLY] = "サウンドのみ", [T_PANE_NOTHING] = "まだ何も選ばれていません。",
    [T_PANE_TEXT] = "%s%s。\n\n選ばなかった画面は元のまま（または元に戻ります）。今インストールされているファイルは先にバックアップされます。",
    [T_PANE_WITH_LOOK_SOUNDS] = "と Switch 2 の見た目・サウンド", [T_PANE_WITH_LOOK] = "（Switch 2 の見た目付き）",
    [T_PANE_AND_SOUNDS] = "とサウンド",
    [T_BK_NONE] = "バックアップはありません", [T_BK_NONE_HELP] = "インストールや削除のときに作られます。",
    [T_BK_HELP] = "この時刻の直前に SDカードにあった 2on1 のファイルです。\n\n" BTN_A "  復元：元に戻します（本体が再起動します）。\n" BTN_X "  削除：このバックアップを SDカードから削除します。",
    [T_BK_MADE_ON] = "作成時のシステムバージョン", [T_BK_NOT_RECORDED] = "記録なし",
    [T_BK_NOW_RUNS] = "この本体は現在 %s です。", [T_BK_OLDER_APP] = "古いバージョンのインストーラーで作成。",
    [T_BTN_CANCEL] = "キャンセル", [T_BTN_INSTALL] = "インストール", [T_BTN_REMOVE] = "削除", [T_BTN_RESTORE] = "復元",
    [T_BTN_DELETE] = "削除", [T_BTN_RESTART] = "再起動", [T_BTN_CLOSE] = "閉じる", [T_BTN_OK] = "OK",
    [T_CHOOSE_SCREEN] = "画面を 1 つ以上選んでください。",
    [T_CHOOSE_SCREEN_PRO] = "Switch 2 のアイコンと数字は選んだ画面に使われます。画面を 1 つ以上選んでください。",
    [T_CF_BUILD] = "この本体のシステムファイルから%s%sを作成してインストールします。",
    [T_CF_ALL] = " 2on1 UI", [T_CF_SOME] = " 2on1 UI の 12 画面中 %d 画面", [T_CF_SOUNDS] = " Switch 2 のサウンド",
    [T_CF_WITH_LOOK_SOUNDS] = "（Switch 2 の見た目とサウンド付き）", [T_CF_WITH_LOOK] = "（Switch 2 の見た目付き）",
    [T_CF_AND_SOUNDS] = "とサウンド",
    [T_CF_NONE] = "ほかのテーマのファイルはありません。",
    [T_CF_BASIC] = "今インストールされている 2on1 のファイルは先にバックアップされます。",
    [T_CF_OTHER] = "2on1 が使う場所に、ほかのツール（または別のバージョンの 2on1）のファイルがあります。これらは置き換えられ、バックアップに保存されます。バックアップを復元すれば元に戻せます。ほかのファイルはそのままです。",
    [T_CF_RESTARTS] = "完了後、本体が再起動します。",
    [T_CF_REMOVE] = "atmosphere/contents にある 2on1 のファイルをすべて削除し、HOMEメニューを元に戻します。\n\nファイルは先にバックアップされます。完了後、本体が再起動します。",
    [T_CF_RESTORE] = "今インストールされている 2on1 のファイルを、%s のバックアップのファイルに置き換えます。%s\n\n完了後、本体が再起動します。",
    [T_CF_RESTORE_UNKNOWN] = "\n\nこのバックアップには作成時のシステムバージョンが記録されていません。%s で作成したものだけを復元してください。",
    [T_CF_RESTORE_OTHER] = "\n\nこのバックアップはシステム %s で作成されました。この本体は現在 %s です。別のバージョン用のファイルは、HOMEメニューが起動しなくなる原因になります。",
    [T_CF_DELETE] = "%s のバックアップを SDカードから削除します。今インストールされているファイルは変わりません。",
    [T_DELETE_FAILED] = "バックアップを削除できませんでした：\n%s",
    [T_PR_INSTALLING] = "インストール中", [T_PR_REMOVING] = "2on1 を削除中", [T_PR_RESTORING] = "復元中",
    [T_PR_PREPARING] = "準備中", [T_PR_ICONS] = "Switch 2 のアイコンを描画中", [T_PR_KEYS] = "システムの鍵を読み込み中…",
    [T_PR_NS2] = "sdmc:/switch/2on1/ns2 をチェック中…", [T_PR_WAIT] = "しばらくお待ちください。本体の電源を切らないでください。",
    [T_DONE_INSTALL] = "2on1 UI をインストールしました。", [T_DONE_REMOVE] = "2on1 を削除しました。",
    [T_DONE_RESTORE] = "バックアップを復元しました。",
    [T_DONE_RESTART] = "HOMEメニューに新しいファイルを読み込ませるため、本体を再起動してください。",
    [T_DONE_BACKUP] = "\n\n前のファイルのバックアップ：\nsdmc:/switch/2on1/backups/%s",
    [T_ERR_SOUNDS] = "Switch 2 のサウンドファイルを読み込めません。", [T_ERR_LAYOUT] = "Switch 2 のレイアウトファイルを読み込めません。",
    [T_ERR_FONT] = "Switch 2 のフォントファイルを読み込めません。", [T_ERR_NO_PACK] = "このソフトにデータパックがありません。",
    [T_ERR_BAD_PACK] = "データパックが壊れています。", [T_ERR_STORAGE] = "システムの保存領域を開けません。",
    [T_ERR_KEYS] = "この本体の鍵を読み込めませんでした。Lockpick_RCM を一度実行してから、このソフトを開き直してください。",
    [T_ERR_STOCK] = "この本体のシステムファイル（バージョン %s）のうち %d 個がデータパックと一致しません：\n%s\n\nこのシステムバージョンにはまだ対応していません。何も変更していません。",
    [T_LANG_TITLE] = "言語", [T_LANG_AUTO] = "本体の設定に合わせる（%s）",
    [T_DISCLAIMER] = "2on1 UI へようこそ！\n\n"
                     "ファンが趣味で作っているプロジェクトで、任天堂の製品ではなく、サポートも受けていません。\n\n"
                     "ファイルはすべて SDカードに置かれ、システムファイルには手を触れません。インストールの前には毎回バックアップを作るので、いつでも元に戻せます。それでも、ご利用は自己責任でお願いします。\n\n"
                     "任天堂のファイルは含まれていません。Switch 2 の部分は、あなた自身の本体のファイルから作ります。",
    [T_BTN_AGREE] = "同意してはじめる", [T_BTN_QUIT] = "終了",
    [T_MOVED] = "2on1 のフォルダーを移動しました。\n\nsdmc:/2on1 にあったものを、バックアップや設定ごと sdmc:/switch/2on1 に移しました。SDカードのルートをすっきりさせるためです。ほかに変更はありません。",
    [T_MOVED_PART] = "2on1 のフォルダーを sdmc:/switch/2on1 に移動しました。\n\n古いフォルダー sdmc:/2on1 の一部の項目は、新しいフォルダーに同じ名前のものがあったため、そのまま残しています。上書きはしていません。確認してから古いフォルダーを削除してください。",
};

static const char *const *const TABLE[LANG_COUNT] = {EN, ZH, JA};
static Lang g_lang = LANG_EN;

void i18n_set(Lang l) { g_lang = l < LANG_COUNT ? l : LANG_EN; }
Lang i18n_get(void) { return g_lang; }

const char *tr(TextId id) {
    if (id >= T_COUNT) return "";
    const char *s = TABLE[g_lang][id];
    return s ? s : EN[id] ? EN[id] : "";
}

const char *i18n_name(Lang l) {
    static const char *const N[LANG_COUNT] = {"English", "简体中文", "日本語"};
    return l < LANG_COUNT ? N[l] : "";
}

Lang i18n_from_system(int set_language) {
    switch (set_language) {
    case 0: return LANG_JA;                                  // SetLanguage_JA
    case 6: case 11: case 15: case 16: return LANG_ZH;       // ZHCN, ZHTW, ZHHANS, ZHHANT
    default: return LANG_EN;
    }
}

// core messages: English, Chinese, Japanese
static const char *const MSG[][LANG_COUNT] = {
    {"system title not found", "找不到系统程序", "システムタイトルが見つかりません"},
    {"system file not found", "找不到系统文件", "システムファイルが見つかりません"},
    {"the Switch 2 sound files are missing", "缺少 Switch 2 音效文件", "Switch 2 のサウンドファイルがありません"},
    {"the Switch 2 icons are missing", "缺少 Switch 2 图标", "Switch 2 のアイコンがありません"},
    {"the Switch 2 HUD font is missing", "缺少 Switch 2 HUD 字体", "Switch 2 の HUD フォントがありません"},
    {"out of memory", "内存不足", "メモリーが足りません"},
    {"nothing is chosen", "没有选择任何内容", "何も選ばれていません"},
    {"cannot write to the SD card", "无法写入 SD 卡", "SDカードに書き込めません"},
    {"backup failed: nothing was changed", "备份失败：没有做任何改动", "バックアップに失敗しました。何も変更していません"},
    {"cannot remove old files (restore the backup)", "无法删除旧文件（请恢复备份）", "古いファイルを削除できません（バックアップを復元してください）"},
    {"cannot move new files in (restore the backup)", "无法放入新文件（请恢复备份）", "新しいファイルを置けません（バックアップを復元してください）"},
    {"cannot write fsmitm.flag", "无法写入 fsmitm.flag", "fsmitm.flag を書き込めません"},
    {"cannot remove files", "无法删除文件", "ファイルを削除できません"},
    {"backup not found", "找不到备份", "バックアップが見つかりません"},
    {"copy failed", "复制失败", "コピーに失敗しました"},
    {"bad backup name", "备份名称无效", "バックアップ名が正しくありません"},
    {"cannot delete the backup", "无法删除备份", "バックアップを削除できません"},
    {"backing up current files", "正在备份当前文件", "今のファイルをバックアップ中"},
    {"installing", "正在安装", "インストール中"},
    {"done", "完成", "完了"},
    {"removing", "正在删除", "削除中"},
    {"removing current files", "正在删除当前文件", "今のファイルを削除中"},
    {"restoring", "正在恢复", "復元中"},
    {"Not found", "找不到", "見つかりません"},
    {"Not a .zs file", "不是 .zs 文件", ".zs ファイルではありません"},
    {"No HUD font inside", "里面没有 HUD 字体", "HUD フォントが入っていません"},
    {"Not a TrueType font", "不是 TrueType 字体", "TrueType フォントではありません"},
    {"No textures inside", "里面没有贴图", "テクスチャが入っていません"},
    {"Not a sound archive", "不是音效档案", "サウンドアーカイブではありません"},
};

const char *tr_msg(const char *english) {
    if (!english) return "";
    for (size_t i = 0; i < sizeof MSG / sizeof *MSG; i++)
        if (!strcmp(MSG[i][0], english)) return MSG[i][g_lang];
    return english;
}

int i18n_missing(void) {
    int n = 0;
    for (int l = 0; l < LANG_COUNT; l++)
        for (int i = 0; i < T_COUNT; i++) n += TABLE[l][i] == NULL;
    return n;
}
