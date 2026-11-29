// ============================================================
//  PyRecT3D/open_compat.h — 命名前缀约定与兼容转换头
//
//  两套符号前缀（一眼区分调用路径）：
//
//    OpenReact3D_*  —— Open React 3D 直调层：直接调用引擎内核 / 内部资源，
//                     不经过 DLL 二次封装。
//    React3D_*      —— DLL / D11 外部导出层：经导出表转发到内核，
//                     外部插件只允许碰这一层。
//
//  兼容说明：
//  用不惯新前缀的开发者可包含本头文件；旧的 React3D_* 直调写法会被
//  宏直接映射到 OpenReact3D_* 直调层符号。本头只做符号名宏映射，
//  不重新声明内部结构体，不穿透内核。
//
//  注意：DLL 外部导出层符号保持 React3D_* 不变，不要在插件侧包含本兼容头
//  去直调 Open 内部符号。
// ============================================================
#pragma once

// 命名空间别名：直调层统一挂在 pyrect3d 下，Open 前缀体现在导出符号名上。
namespace OpenReact3D = pyrect3d;

// ---------- 兼容宏映射：旧直调名 → Open 前缀直调层 ----------
// 真实清单由 D11 / 导出清单自动生成；下列为示例映射，保持一一对应。
// 用法：旧代码里写 React3D_Render_DrawRect，会被展开为 OpenReact3D_Render_DrawRect。

#define React3D_Render_DrawRect      OpenReact3D_Render_DrawRect
#define React3D_Render_DrawLine      OpenReact3D_Render_DrawLine
#define React3D_Render_DrawPoint     OpenReact3D_Render_DrawPoint
#define React3D_Event_Post           OpenReact3D_Event_Post
#define React3D_Event_Subscribe      OpenReact3D_Event_Subscribe
#define React3D_UI_AddWidget         OpenReact3D_UI_AddWidget
#define React3D_Video_Play           OpenReact3D_Video_Play
#define React3D_Video_Stop           OpenReact3D_Video_Stop

// 反向别名：Open 前缀直调层 → 旧 React3D 写法（便于老文档/老代码对照）。
#define OpenReact3D_Render_DrawRect  React3D_Render_DrawRect
#define OpenReact3D_Render_DrawLine  React3D_Render_DrawLine
#define OpenReact3D_Render_DrawPoint React3D_Render_DrawPoint

// 防重复包含守卫：兼容头不参与 DLL 导出，仅编译期符号重映射。
#endif // OPEN_REACT3D_COMPAT_H
