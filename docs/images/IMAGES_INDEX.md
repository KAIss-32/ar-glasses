# 项目高清图片资源清单（`docs/images/`）

本目录提取自《“光引驰途”AR智能眼镜》申报文档与《光护骑程-光电设计竞赛演示》PPT，保留**原始未压缩分辨率与原生格式（PNG / JPG）**，已自动过滤通用装饰图标与网络参考配图，并对跨文档重复图片保留最高分辨率版本。

| 编号 | 相对路径 | 图片内容说明 | 分辨率 | 格式 | 来源 |
| :---: | :--- | :--- | :---: | :---: | :--- |
| 01 | `docs/images/01_hardware_and_design/01_ar_glasses_overview.png` | AR智能眼镜实物图及显示效果图 | 1308×517 | PNG | Word 文档 图5 |
| 02 | `docs/images/01_hardware_and_design/02_ar_glasses_closeup.jpg` | 骑手AR眼镜实物特写照 | 504×378 | JPEG | PPT 第5页 |
| 03 | `docs/images/01_hardware_and_design/03_ar_glasses_display_demo.png` | AR眼镜棱镜左转箭头显示实拍 | 926×692 | PNG | PPT 第7页 |
| 04 | `docs/images/01_hardware_and_design/04_ar_optical_path_design.jpg` | AR显示光路与光学器件设计高清图 | 1705×1044 | JPEG | PPT 第6页 / Word 图2（选取更高清原版） |
| 05 | `docs/images/01_hardware_and_design/05_order_clips_on_bags.png` | 多光电订单夹挂载外卖袋发光实拍图 | 588×354 | PNG | PPT 第5页 |
| 06 | `docs/images/01_hardware_and_design/06_order_clip_schematic_pcb.png` | 订单夹原理图与PCB布线高清图 | 1192×597 | PNG | Word 文档 图7 / PPT 第16页（选取更高清原版） |
| 07 | `docs/images/01_hardware_and_design/07_glasses_3d_shell_model.png` | AR眼镜3D打印遮光外壳三维建模图 | 618×437 | PNG | PPT 第16页 |
| 08 | `docs/images/02_principles_and_architecture/08_same_color_positioning_principle.png` | 同色光技术定位原理组合图 | 1035×606 | PNG | Word 文档 图1 / 图6 |
| 09 | `docs/images/02_principles_and_architecture/09_wifi_workflow_flowchart.png` | WiFi双通道通信工作流程图 | 770×325 | PNG | Word 文档 图3 |
| 10 | `docs/images/02_principles_and_architecture/10_step1_merchant_screen.png` | 步骤1：商家显示屏选择订单夹示意图 | 667×426 | PNG | PPT 第10页 |
| 11 | `docs/images/02_principles_and_architecture/11_step2_color_sync_diagram.png` | 步骤2：订单夹与眼镜RGB同色光同步示意图 | 651×768 | PNG | PPT 第11页 |
| 12 | `docs/images/02_principles_and_architecture/12_step3_prism_dark_target_view.png` | 步骤3：棱镜内唯一暗标与异色高亮对比示意图 | 616×768 | PNG | PPT 第12页 |
| 13 | `docs/images/03_demos_and_software/13_same_color_lens_real_test.png` | 同色光定位镜片视角实拍对比图（暗标锁定） | 996×1081 | PNG | PPT 第5页 |
| 14 | `docs/images/03_demos_and_software/14_app_and_prism_navigation.png` | 手机APP界面及棱镜显示导航信息组合图 | 724×786 | PNG | Word 文档 图8 |
| 15 | `docs/images/03_demos_and_software/15_navigation_arrows_3dir.png` | 高德导航监听与直行/左转/右转三方向棱镜实拍 | 728×789 | PNG | PPT 第8页 |
| 16 | `docs/images/03_demos_and_software/16_mobile_app_ble_ui.png` | 手机端蓝牙连接与高德通知监听APP界面 | 408×794 | PNG | PPT 第8页 |
| 17 | `docs/images/03_demos_and_software/17_app_inventor_blocks.png` | 手机端蓝牙与通知监听图形化编程完整逻辑块 | 668×797 | PNG | PPT 第8页 |
| 18 | `docs/images/03_demos_and_software/18_simulated_nav_live_demo.png` | 手机分屏模拟导航与AR眼镜实时显示实拍 | 480×854 | PNG | PPT 第9页 |
| 19 | `docs/images/03_demos_and_software/19_head_tracking_order_pages.png` | 头部姿态交互与订单详情双页效果图 | 830×389 | PNG | Word 文档 图4 |
| 20 | `docs/images/03_demos_and_software/20_prism_order_detail_1.jpg` | 棱镜内 Order 1 订单详情页实拍图 | 844×1125 | JPEG | PPT 第13页 |
| 21 | `docs/images/03_demos_and_software/21_prism_order_detail_2.jpg` | 棱镜内 Order 2 订单详情页实拍图 | 844×1125 | JPEG | PPT 第13页 |
| 22 | `docs/images/04_background_and_cover/22_rider_scale_chart_2020_2025.png` | 2020-2025年全国外卖骑手规模增长统计图 | 1091×553 | PNG | PPT 第2页 |
| 23 | `docs/images/04_background_and_cover/23_ppt_cover_hero.png` | 项目封面AR智能眼镜主视觉图 | 1147×717 | PNG | PPT 第1页 |

## GitHub `README.md` 快速引用示例

将解压后的 `docs/` 文件夹直接放入 GitHub 仓库根目录并 `git push` 后，可在 `README.md` 中直接使用以下路径插入图片：

```markdown
![AR智能眼镜实物与显示效果](docs/images/01_hardware_and_design/01_ar_glasses_overview.png)
![AR显示光路设计](docs/images/01_hardware_and_design/04_ar_optical_path_design.jpg)
![订单夹原理图与PCB布线](docs/images/01_hardware_and_design/06_order_clip_schematic_pcb.png)
![同色光定位原理](docs/images/02_principles_and_architecture/08_same_color_positioning_principle.png)
![同色光镜片实拍效果](docs/images/03_demos_and_software/13_same_color_lens_real_test.png)
![手机APP与棱镜导航演示](docs/images/03_demos_and_software/14_app_and_prism_navigation.png)
```
