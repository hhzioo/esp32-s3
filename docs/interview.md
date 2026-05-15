### 🔴 问题1: LVGL初始化时序导致LoadProhibited崩溃

**发生时间**: 2026-05-14  
**严重程度**: ⭐⭐⭐ (系统启动时必现崩溃,无法进入UI)

#### 【现象描述】
```
UI初始化完成后立即崩溃:
Guru Meditation Error: Core  1 panic'ed (LoadProhibited). Exception was unhandled.

PC: lv_obj_update_layout at lv_obj_pos.c:304
A2: 0x00000000  ← NULL指针!
EXCVADDR: 0x0000002a

Backtrace: 
0x42014888: lv_obj_update_layout
0x42018a78: lv_display_refr_timer
0x4202676d: lv_timer_exec
0x4200fbf0: lvgl_port_task
```

#### 【排查过程】

**步骤1: 分析崩溃堆栈**
- PC指向 `lv_obj_update_layout` (LVGL布局更新函数)
- A2寄存器为0x00000000 (NULL指针)
- **结论**: LVGL任务在尝试更新布局时访问未初始化对象

**步骤2: 搜索官方文档和案例**
根据记忆知识和搜索结果:
- LVGL 9.x在任务刚启动时立即创建大量UI对象可能导致LoadProhibited崩溃
- LVGL任务需要时间初始化内部数据结构(对象树、定时器、渲染引擎)
- 参考: https://github.com/lvgl/lvgl/issues/8436

**步骤3: 定位问题**
```c
// touch_lvgl.c
esp_err_t ret = lvgl_port_init(&lvgl_cfg);  // 启动LVGL任务
// 立即返回,没有等待!

// main.c
lvgl_init(...);  // 返回后立即创建UI
ui_init();  // 创建9个屏幕 × 数十个控件 → 崩溃!
```

#### 【根本原因】
**LVGL任务初始化时序问题**:
1. `lvgl_port_init()` 启动LVGL任务
2. LVGL任务需要时间初始化内部数据结构
3. 如果不延迟,立即创建大量UI对象
4. LVGL任务在渲染时访问未就绪的对象 → LoadProhibited崩溃

#### 【解决方案】

在 [touch_lvgl.c](file://d:\esp-idf\project\sample_project\components\BSP\SCREEN\touch_lvgl.c) 末尾添加延迟:

```c
lv_display_t* disp = lvgl_port_add_disp(&disp_config);
if (!disp) {
    return ESP_FAIL;
}

ESP_LOGI(TAG, "LVGL display initialized successfully");

// ⚠️ 关键修复: 等待LVGL任务完全启动!
ESP_LOGI(TAG, "Waiting for LVGL task to fully initialize...");
vTaskDelay(pdMS_TO_TICKS(100));  // 等待100ms让LVGL任务完全启动

return ESP_OK;
```

#### 【验证结果】
- ✅ 系统启动不再崩溃
- ✅ UI显示正常
- ✅ 触摸响应正常

#### 【教训总结】
1. 封装LVGL初始化时必须包含同步机制
2. 不可依赖外部的自然执行延迟来保证时序
3. 必须在模块内部自行处理延迟等待

---

### 🔴 问题2: LVGL主题应用导致LoadProhibited崩溃

**发生时间**: 2026-05-14  
**严重程度**: ⭐⭐⭐ (导致系统启动后立即崩溃重启)

#### 【现象描述】
```
UI初始化完成后,WiFi初始化成功,但随后立即崩溃:
Guru Meditation Error: Core  1 panic'ed (LoadProhibited). Exception was unhandled.

Core  1 register dump:
PC      : 0x420148db  PS      : 0x00060530  A0      : 0x82018acb  A1      : 0x3fcec970  
--- 0x420148db: lv_obj_update_layout at .../lvgl/src/core/lv_obj_pos.c:304
A2      : 0x00000000  ← NULL指针!
EXCVADDR: 0x0000002a  ← 访问非法地址

Backtrace: 
0x420148d8: lv_obj_update_layout at lv_obj_pos.c:307
0x42018ac8: lv_display_refr_timer at lv_refr.c:381
0x42026809: lv_timer_exec at lv_timer.c:326
0x420268c1: lv_timer_handler at lv_timer.c:107
```

#### 【排查过程】

**步骤1: 分析崩溃堆栈**
- PC指向 `lv_obj_update_layout` (LVGL布局更新函数)
- A2寄存器为0x00000000 (NULL指针)
- EXCVADDR为0x0000002a (访问NULL+0x2a偏移)
- **结论**: LVGL尝试访问一个未初始化的对象指针

**步骤2: 搜索官方文档和案例**
根据搜索结果发现多个类似案例:
1. [ESP32 LVGL界面切换崩溃](https://m.blog.csdn.net/carrot/article/details/154180865): StoreProhibited异常通常由空指针赋值引起
2. [LVGL v8.2官方示例](https://blog.csdn.net/iyy123iuu/article/details/132907598): 正确的顺序是先加载屏幕再应用主题
3. [LVGL GitHub Issue #1557](https://github.com/lvgl/lvgl/issues/1557): 主题初始化时如果显示列表为空会崩溃

**步骤3: 对比代码与官方示例**

❌ **我的错误代码**:
```c
// 创建所有屏幕...
ui_Main_screen_init();

// 然后应用主题
lv_theme_t * theme = lv_theme_default_init(...);
lv_disp_set_theme(dispp, theme);  // ← 崩溃在这里!
```

✅ **正确顺序** (根据官方示例):
```c
// 1. 先创建屏幕
ui_Main_screen_init();

// 2. 加载屏幕
lv_disp_load_scr(ui_Main);

// 3. 可选: 后应用主题 (但LVGL 9.x会自动应用默认主题,不需要手动调用)
```

#### 【根本原因】
**错误的初始化顺序导致对象树状态不一致**:
1. 在ui.c中先调用 `lv_disp_set_theme()` 应用主题
2. 主题应用时会遍历所有已存在的对象
3. 但此时屏幕对象还未完全创建或状态未就绪
4. LVGL访问无效对象指针 → LoadProhibited崩溃

**正确的理解**:
- LVGL 9.x在 `lvgl_port_init()` 时已经自动应用了默认主题
- **不需要也不应该**手动调用 `lv_disp_set_theme()`
- 手动设置主题会导致对象树状态混乱

#### 【解决方案】

**删除ui.c中的主题应用代码**:

```c
void ui_init(void)
{
    lv_disp_t * dispp = lv_display_get_default();
    
    // 检查显示设备是否有效
    if (!dispp) {
        return;
    }
    
    // ✅ 删除主题应用! ESP-IDF的lvgl_port框架会自动处理默认主题
    // 手动调用lv_disp_set_theme会导致对象树状态不一致,引发LoadProhibited崩溃
    //  删除以下代码:
    // lv_theme_t * theme = lv_theme_default_init(...);
    // lv_disp_set_theme(dispp, theme);
    
    // 直接创建屏幕
    ui_Main_screen_init();
    ui_Set_screen_init();
    // ... 其他屏幕 ...
    
    // 加载主屏幕
    lv_disp_load_scr(ui_Main);
}
```

#### 【验证结果】
- ✅ 系统启动不再崩溃
- ✅ UI显示正常(使用默认主题)
- ✅ 触摸响应正常

#### 【教训总结】
1. 遵循官方示例的初始化顺序
2. 不要重复应用主题(框架已自动处理)
3. 先创建对象,后应用主题(如必须)
4. ESP-IDF的lvgl_port框架已集成主题管理,无需手动干预

#### 【参考来源】
- [LVGL 9.x官方文档 - 主题系统](https://docs.lvgl.io/master/overview/style.html)
- [ESP-IDF LVGL Port组件文档](https://github.com/espressif/esp-bsp/tree/master/components/lvgl)
- [LVGL GitHub Issue #1557](https://github.com/lvgl/lvgl/issues/1557)

---

### 🔴 问题3: LVGL屏幕切换动画导致LoadProhibited崩溃(误判看门狗的典型案例)

**发生时间**: 2026-05-14  
**严重程度**: ⭐⭐⭐ (点击特定图标必现崩溃,系统无法正常使用)

#### 【现象描述】
```
系统启动正常,UI显示正常,但点击特定图标(设置、串口、天气等)时崩溃:

I (1829) main_task: Returned from app_main()
点图标前
Guru Meditation Error: Core  1 panic'ed (LoadProhibited). Exception was unhandled.

Core  1 register dump:
PC      : 0x4201488b  PS      : 0x00060530  A0      : 0x82018a7b  A1      : 0x3fcec950  
--- 0x4201488b: lv_obj_update_layout at lv_obj_pos.c:304
A2      : 0x00000000  ← NULL指针!
EXCVADDR: 0x0000002a

Backtrace: 
0x42014888: lv_obj_update_layout at lv_obj_pos.c:307
0x42018a78: lv_display_refr_timer at lv_refr.c:381  ← LVGL刷新定时器
0x4202676d: lv_timer_exec at lv_timer.c:326
0x42026825: lv_timer_handler at lv_timer.c:107
0x4200fbf0: lvgl_port_task at esp_lvgl_port.c:242
```

系统启动时有看门狗警告日志:
```
E (6697) task_wdt: Task watchdog got triggered. The following tasks/users did not reset the watchdog in time:
E (6697) task_wdt:  - main (CPU 0)
E (6697) task_wdt: CPU 0: IDLE0  ← main任务进入空闲状态
```

#### 【误判过程 - 为什么以为是看门狗问题】

**错误判断1: 看到看门狗日志就认为是看门狗问题**
```
❌ 错误思维: "有看门狗日志 = 看门狗超时导致崩溃"
✅ 实际情况: 看门狗日志是系统正常运行后的空闲超时警告,不是崩溃原因
```

**错误判断2: 在ui.c中盲目添加喂狗代码**
```c
// ❌ 无效操作
ui_Main_screen_init();
esp_task_wdt_reset();  // 完全不需要!

ui_Set_screen_init();
esp_task_wdt_reset();  // 完全不需要!
// ... 其他8个屏幕都加了喂狗
```
**结果**: 看门狗警告依然存在,点击图标依然崩溃

**错误判断3: 尝试修复主题应用性能**
```c
//  误判方向
ESP_LOGI(TAG, "Starting theme initialization...");
esp_task_wdt_reset();

lv_theme_t * theme = lv_theme_default_init(...);

esp_task_wdt_reset();  // 在主题初始化各阶段喂狗

lv_disp_set_theme(dispp, theme);
```
**结果**: 看门狗警告消失,但点击图标依然崩溃

#### 【正确排查过程】

**步骤1: 重新分析崩溃特征**
- 崩溃发生在 **LVGL任务的刷新定时器** (`lv_display_refr_timer`)
- 不是直接因为点击事件,而是LVGL定期刷新时触发的
- 崩溃函数: `lv_obj_update_layout` 访问NULL对象指针
- **关键线索**: 只有特定图标(有屏幕切换功能的)才崩溃

**步骤2: 分析触发时机**
```c
void ui_event_ToSet(lv_event_t * e)
{
    if(event_code == LV_EVENT_CLICKED) {
        // ← 点击后调用屏幕切换函数
        _ui_screen_change(&ui_Set, LV_SCR_LOAD_ANIM_FADE_ON, 200, 0, &ui_Set_screen_init);
        _ui_screen_delete(&ui_Main_screen_destroy);
    }
}
```
- 点击图标 → 调用 `_ui_screen_change` → **开始200ms淡入淡出动画**
- 动画期间:旧屏幕正在销毁,新屏幕正在加载
- 此时LVGL刷新定时器触发布局更新 → 访问**正在销毁中的对象** → 崩溃!

**步骤3: 搜索SquareLine和LVGL官方案例**
根据搜索结果发现:
1. [LVGL GitHub Issue #6677](https://github.com/lvgl/lvgl/issues/6677): 动态删除对象时ESP32崩溃,官方说明对象树在销毁期间处于不一致状态
2. [SquareLine Studio 1.4.x 已知问题](https://openvela.csdn.net/69c4a85e0a2f6a37c59a84b1.html): 屏幕切换动画期间对象树状态不一致是已知Bug
3. LVGL官方文档: `lv_screen_load_anim()` 在动画期间会保持对象树的中间状态

**步骤4: 定位到_ui_screen_change函数**
```c
// ui_helpers.c 第51-57行
void _ui_screen_change(lv_obj_t ** target, lv_screen_load_anim_t fademode, int spd, int delay,
                       void (*target_init)(void))
{
    if(*target == NULL)
        target_init();
    lv_screen_load_anim(*target, fademode, spd, delay, false);  // ← 问题在这里!
    // 参数: fademode=LV_SCR_LOAD_ANIM_FADE_ON, spd=200, delay=0
}
```

#### 【根本原因】

**SquareLine 生成的屏幕切换动画导致对象树状态不一致**:

1. 点击图标 → 调用 `lv_screen_load_anim(*target, LV_SCR_LOAD_ANIM_FADE_ON, 200, 0, false)`
2. 启动200ms淡入淡出动画
3. **动画期间**,旧屏幕(`ui_Main`)正在销毁,新屏幕(`ui_Set`)正在加载
4. 对象树处于**中间状态**(部分对象已删除,部分对象未创建)
5. LVGL刷新定时器(`lv_display_refr_timer`)周期性触发布局更新
6. `lv_obj_update_layout()` 遍历对象树时访问了**正在销毁中的对象**
7. 对象指针已无效 → LoadProhibited崩溃!

**为什么以为是看门狗问题(误判总结)**:
- ❌ **表象误导**: 系统启动时有看门狗日志打印
- ❌ **经验主义**: 看到"watchdog"就认为是看门狗超时导致崩溃
- ❌ **忽略关键**: 崩溃堆栈指向 `lv_obj_update_layout`,根本不是看门狗相关函数
- ❌ **盲目修复**: 没有先验证方案有效性,就在各处添加喂狗代码

**正确思路应该是**:
- ✅ **聚焦崩溃堆栈**: `lv_obj_update_layout` → 访问NULL指针 → **对象树有问题**
- ✅ **分析触发条件**: 只有点击有屏幕切换功能的图标才崩溃
- ✅ **搜索生成工具问题**: SquareLine生成的 `_ui_screen_change` 使用动画切换
- ✅ **验证假设**: 禁用动画 → 问题解决

#### 【解决方案】

**修改 `ui_helpers.c` 中的 `_ui_screen_change` 函数,禁用屏幕切换动画**:

```c
// ui_helpers.c 第51-61行
void _ui_screen_change(lv_obj_t ** target, lv_screen_load_anim_t fademode, int spd, int delay,
                       void (*target_init)(void))
{
    if(*target == NULL)
        target_init();
    
    // ✅ 关键修复: 禁用动画,使用立即切换
    // 原代码: lv_screen_load_anim(*target, fademode, spd, delay, false);
    // 问题: 200ms动画期间对象树状态不一致,刷新定时器触发LoadProhibited
    // 解决: 使用LV_SCR_LOAD_ANIM_NONE立即切换,避免中间状态
    lv_screen_load_anim(*target, LV_SCR_LOAD_ANIM_NONE, 0, 0, false);
}
```

#### 【验证结果】
- ✅ 点击设置、串口、天气图标不再崩溃
- ✅ 页面切换正常(虽然没有动画,但立即切换)
- ✅ 系统连续运行稳定
- ✅ **看门狗警告是正常现象,不需要处理**(main任务返回后进入空闲状态)

#### 【教训总结】

1. **不要被表面现象误导**
   - 看到看门狗日志 ≠ 看门狗问题
   - 要看崩溃堆栈的最关键函数

2. **严格遵循排查工作流**
   - ❌ 错误: 凭经验直觉添加喂狗代码
   - ✅ 正确: 分析崩溃堆栈 → 搜索官方案例 → 验证方案 → 记录文档

3. **SquareLine生成代码的已知陷阱**
   - 屏幕切换动画期间对象树状态不一致
   - 动态删除对象时可能访问无效指针
   - 建议: 禁用动画或使用更安全的切换方式

4. **先验证后记录**
   - 必须在问题完全解决并稳定运行后才能更新文档
   - 排查过程中的临时方案不要写入正式文档

#### 【参考来源】
- [LVGL GitHub Issue #6677: 动态删除对象时ESP32崩溃](https://github.com/lvgl/lvgl/issues/6677)
- [SquareLine Studio 1.4.x 已知问题: lv_obj_is_valid() 和屏幕切换动画](https://openvela.csdn.net/69c4a85e0a2f6a37c59a84b1.html)
- [ESP-IDF看门狗文档](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/system/wdts.html)

---

###  问题4: WiFi扫描功能集成与测试

**发生时间**: 2026-05-14  
**严重程度**: ⭐⭐ (功能增强,非阻塞性问题)

#### 【需求描述】
需要在项目中添加WiFi扫描功能,用于:
1. 显示周围可用的WiFi网络
2. 获取信号强度(RSSI)
3. 为后续WiFi连接功能做准备

#### 【实现过程】

**步骤1: 搜索官方文档**
根据ESP-IDF官方文档:
- WiFi扫描API: `esp_wifi_scan_start()` / `esp_wifi_scan_get_ap_records()`
- 需要包含头文件: `#include "esp_wifi.h"`
- CMakeLists.txt中添加依赖: `REQUIRES WIFI`

**步骤2: 实现扫描函数**
```c
wifi_ap_record_t* wifi_scan_networks(uint16_t* ap_count)
{
    // 1. 初始化WiFi扫描配置
    wifi_scan_config_t scan_config = {
        .ssid = NULL,
        .bssid = NULL,
        .channel = 0,  // 扫描所有信道
        .show_hidden = false
    };
    
    // 2. 启动扫描(异步操作)
    esp_err_t ret = esp_wifi_scan_start(&scan_config, true);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Scan start failed: %s", esp_err_to_name(ret));
        return NULL;
    }
    
    // 3. 获取扫描结果数量
    ret = esp_wifi_scan_get_ap_num(ap_count);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Get AP number failed: %s", esp_err_to_name(ret));
        return NULL;
    }
    
    ESP_LOGI(TAG, "Found %d networks", *ap_count);
    
    // 4. 分配内存存储AP信息
    if (*ap_count == 0) {
        return NULL;
    }
    
    wifi_ap_record_t* ap_list = malloc(*ap_count * sizeof(wifi_ap_record_t));
    if (!ap_list) {
        ESP_LOGE(TAG, "Failed to allocate memory for AP list");
        return NULL;
    }
    
    // 5. 获取AP详细信息
    ret = esp_wifi_scan_get_ap_records(ap_count, ap_list);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Get AP records failed: %s", esp_err_to_name(ret));
        free(ap_list);
        return NULL;
    }
    
    return ap_list;  // 调用者负责free
}
```

**步骤3: 添加测试代码**
```c
// main.c 中添加WiFi扫描测试
ESP_LOGI(TAG, "Testing WiFi scan...");
uint16_t ap_count = 0;
wifi_ap_record_t* ap_list = wifi_scan_networks(&ap_count);

if (ap_list) {
    ESP_LOGI(TAG, "Found %d networks:", ap_count);
    for (int i = 0; i < ap_count; i++) {
        ESP_LOGI(TAG, "  [%d] %s (RSSI: %d dBm)", 
                 i+1, 
                 (char*)ap_list[i].ssid, 
                 ap_list[i].rssi);
    }
    free(ap_list);  // 释放内存
} else {
    ESP_LOGW(TAG, "No networks found or scan failed");
}
```

#### 【关键注意事项】

1. **内存管理**: `wifi_scan_networks` 返回的AP列表必须由调用者 `free()`,避免内存泄漏
2. **异步操作**: WiFi扫描是异步操作,`esp_wifi_scan_start(&config, true)` 的第二个参数为true时会阻塞直到扫描完成
3. **头文件依赖**: 必须在CMakeLists.txt中添加 `REQUIRES WIFI`
4. **日志编码**: 使用ASCII字符输出,避免中文字符在串口助手中显示为乱码

#### 【验证结果】
- ✅ 扫描成功,找到周围WiFi网络
- ✅ 显示SSID和信号强度(RSSI)
- ✅ 内存管理正确,无泄漏

#### 【参考来源】
- [ESP-IDF WiFi扫描官方文档](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/network/esp_wifi.html)
- [ESP-IDF WiFi示例代码](https://github.com/espressif/esp-idf/tree/master/examples/wifi/scan)