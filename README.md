# 崛起风格斩斧 / Rise-Style Switch Axe · v1.1.0-Recomp

MHGU Recomp · [中文](#中文) · [English](#english)

## 中文

[下载完整版](https://github.com/Akumi-xu/MHGU-Rise-Style-Switch-Axe/releases/download/v1.1.0-Recomp/Rise-Style-Switch-Axe-v1.1.0-Recomp-Full.zip) · [下载裁剪版](https://github.com/Akumi-xu/MHGU-Rise-Style-Switch-Axe/releases/download/v1.1.0-Recomp/Rise-Style-Switch-Axe-v1.1.0-Recomp-ARC-Trimmed.zip) · [发布页](https://github.com/Akumi-xu/MHGU-Rise-Style-Switch-Axe/releases/tag/v1.1.0-Recomp)

### v1.1 更新

- 修复[轰龙飞石连续命中打断属性充填反击](https://github.com/Akumi-xu/MHGU-Rise-Style-Switch-Axe/issues/1)的问题。首次有效受击按原有减伤结算，反击成功动作开始前的连续普通命中不再重复扣血或引发气绝。此前积累的气绝值保留。
- 正面、侧面和背面均可反击飞石与咆哮。反击斩仍需实际命中才能造成伤害。

### v1.0.20–v1.0.21

- 修复高出力变回斧形态后，待机时反复出现的金白光团和电弧。保留剑形态强化光效和飞翔龙剑的延迟爆炸。
- 调整属性充填反击。有效窗口内可从任意方向受击触发，无需先砍中怪物。反击伤害仍按实际命中结算。
- 按曙光数据调整武器判定范围和挂点，补充部分受击类型的霸体处理。核对攻击时机、减伤和无敌窗口。
- 翔虫受身时松开 ZL，按 Y 可在落地后使用选中的回复药。

### v1.0.11–v1.0.19

- 修复翻滚和连招中普通追击抢先发动的问题。在虫技可用的重叠窗口内，按住 X 或 A 后最多 4 帧内补按 ZL 也能发动虫技。单键追击在这些窗口最多等待 4 帧，松键可提前执行。
- 修复小台阶打断剑变斧和地面虫技的问题。普通斧转剑仍需剑槽超过 35 点，低槽时保留装填。
- 改善零距离属性解放对头、翼、腿和尾部的跟随。挂点深入地面超过约 2 米时提前引爆，避免角龙出土把猎人重新拉起。
- 使用 GU 原生特效统一剑形态电光、强化、解放和虫技表现，减少变形与收刀后的残留。

### 早期版本更新

- 新增猎人战斗配音和手柄震动，调整反击提示、虫技与终结爆炸的音效、特效和镜头震动。
- 零距离属性解放跟随刺中的部位转向，减少头部、翼部、尾部和腿部的推挤偏移。附着时抵抗普通击飞并减伤，气绝仍可打断。
- 压缩解放前 72 帧减伤 70% 并抵抗击飞。补齐斧横扫的霸体，核对金刚连斧、属性充填反击、斩击充能和铁虫丝步伐的受击窗口。

### MOD 功能

- 斩斧支持斧剑变形连段、斧强化、高出力、瓶追击、属性解放、零距离解放和压缩解放，配有专用动作、音效、特效和剑槽显示。
- 红书和蓝书可分别设置突进攻击、解放终结、挥舞后变形及两组铁虫丝技。战斗中按 ZL+X+A 切换书页，可衔接先驱或触发合气。
- 持武时，ZL+X 可选金刚连斧、飞翔龙剑或铁虫丝步伐，ZL+A 可选斩击充能或属性充填反击。支持疾翔、空中悬停、翔虫受身及空中攻击。
- 高速变形 Lv3、翔虫使 Lv3、合气 Lv2 常驻。强化持续、瓶变形强化、刃鳞打磨、风绕、业铠【修罗】可另选最多三项。技能按角色保存，两书共用。
- 可设置按键提示、疾替之书图标和动态持武提示。崛起风格下隐藏并停用原生狩技，切回公会风格后恢复。

### 安装方法

1. 使用支持 Forge 2.0 的 MHGU Recomp。两包功能相同，只安装一个。支持 ARC 差分合并时可选裁剪版（ARC-Trimmed），不支持或不确定时选完整版（Full）。
2. 关闭游戏。升级时将旧版 RiseSwitchAxe 和 RiseCommon 文件夹移出 mods 备份，避免直接覆盖或同时加载。
3. 将所选压缩包解压到 mods/RiseSwitchAxe/，确保插件路径为 `mods/RiseSwitchAxe/romfs/nativeNX/plugins/rise_switch_axe.nro`。启用该 MOD 后启动游戏。
4. 装备斩斧，在装备箱的风格列表选择「崛起风格」并确认。再选该行按 A 或 X 打开替换技。L/R 切换红蓝书，A 选择和确认，B 返回。按 X 进入「斩斧设置」，选择「斩斧技能」可预览并保存等级。

### 更新与停用

更新前备份旧版，保留角色设置。不要同时加载其他替换斩斧动作或装备箱同一菜单资源的 MOD。停用时先切回公会风格，关闭游戏后移出 `mods/RiseSwitchAxe`。

Windows Recomp 0.22.2、Forge 2.0.0 单人训练任务使用裁剪版和脚本输入。轰龙飞石、近身咆哮、远距离咆哮和蓄力大吼共 20 组测试均触发反击，反击中未出现气绝。未单独实测完整版、实体手柄、高气绝积累、安卓和联机。

## English

[Download Full](https://github.com/Akumi-xu/MHGU-Rise-Style-Switch-Axe/releases/download/v1.1.0-Recomp/Rise-Style-Switch-Axe-v1.1.0-Recomp-Full.zip) · [Download ARC-Trimmed](https://github.com/Akumi-xu/MHGU-Rise-Style-Switch-Axe/releases/download/v1.1.0-Recomp/Rise-Style-Switch-Axe-v1.1.0-Recomp-ARC-Trimmed.zip) · [Release page](https://github.com/Akumi-xu/MHGU-Rise-Style-Switch-Axe/releases/tag/v1.1.0-Recomp)

### What's new in v1.1

- Fixed [Tigrex rock throws interrupting Elemental Burst Counter](https://github.com/Akumi-xu/MHGU-Rise-Style-Switch-Axe/issues/1). The first hit still deals reduced damage. Additional ordinary hits before the counter animation starts no longer deal damage or cause a stun. Existing stun buildup is preserved.
- Rock throws and roars can trigger the counter from the front, side or rear. The counterattack still has to connect to deal damage.

### v1.0.20–v1.0.21

- Fixed the recurring gold-white glow and electric arcs when returning to axe idle in Amped State. Sword effects and the delayed Soaring Wyvern Blade explosion remain intact.
- Elemental Burst Counter can now trigger on eligible incoming hits from any direction during its active window, even if the blade misses. The counterattack still needs to connect to deal damage.
- Updated weapon hitboxes and attachment points using Sunbreak data. Extended armor coverage for several hit types and checked attack timing, damage reduction and invulnerability windows.
- Release ZL and press Y during Wirefall to drink the selected potion after landing.

### v1.0.11–v1.0.19

- Fixed normal follow-ups taking priority over Silkbinds after rolls and during combos. When both moves are available, hold X or A and press ZL within four frames. A normal follow-up may wait up to four frames in these windows. Release the button to act sooner.
- Fixed small drops interrupting sword-to-axe morphs and grounded Silkbinds. A normal axe-to-sword morph still requires more than 35 gauge points. Low gauge still triggers a reload.
- Improved Zero Sum Discharge tracking on heads, wings, legs and tails. If the contact point sinks more than about two metres below ground, the discharge ends with an early explosion so a resurfacing Diablos cannot pull the hunter back up.
- Reworked sword electricity, buffs, discharges and Silkbinds using native GU effects and reduced lingering effects after morphing or sheathing.

### Earlier updates

- Added hunter voice lines and controller rumble. Updated counter cues, Silkbind effects, finisher sounds and camera shake.
- Zero Sum Discharge now follows the struck body part more closely, reducing displacement on heads, wings, tails and legs. The attached hunter resists ordinary knockback and takes reduced damage. Stun can still interrupt the attack.
- Compressed Finishing Discharge now resists knockback and reduces damage by 70% for the first 72 frames. Restored armor during the axe sweep and checked the protection windows for Invincible Gambit, Elemental Burst Counter, Switch Charger and Wire Step.

### Features

- Axe and sword morph combos, Axe Boost, Amped State, phial follow-ups, Element Discharge, Zero Sum Discharge and Compressed Finishing Discharge, with custom animations, audio, effects and gauges.
- Each scroll has three weapon choices and two Silkbind slots. Press ZL+X+A to swap scrolls, use Swap Evade or trigger Redirection.
- Choose Invincible Gambit, Soaring Wyvern Blade or Wire Step for ZL+X, and Switch Charger or Elemental Burst Counter for ZL+A. Wiredash, midair hang, Wirefall and aerial attacks are included.
- Rapid Morph Lv3, Wirebug Whisperer Lv3 and Redirection Lv2 are always active. Choose up to three additional skills from Power Prolonger, Phial Switch Boost, Bladescale Hone, Wind Mantle and Mail of Hellfire. Skills are saved per character and shared across scrolls.
- Customize button hints, scroll icons and automatic hint hiding. Rise Style hides and disables Hunter Arts. Switch back to Guild Style to restore them.

### Installation

1. Use MHGU Recomp with Forge 2.0 support. Install only one edition. Both have the same features. Choose ARC-Trimmed if your build supports ARC merging. Otherwise, or if unsure, choose Full.
2. Close the game. If upgrading, move old RiseSwitchAxe and RiseCommon folders outside mods as backups.
3. Extract the archive into mods/RiseSwitchAxe/ so the plugin is at `mods/RiseSwitchAxe/romfs/nativeNX/plugins/rise_switch_axe.nro`. Enable the mod and launch the game.
4. Equip a Switch Axe and confirm Rise Style at the Item Box. Select the same row and press A or X to open Switch Skills. Use L/R to change scrolls, A to select and confirm, and B to go back. Press X and open SA Skills to preview and save skill levels.

### Updating and disabling

Back up the previous version and keep your character settings. Avoid other mods replacing the same Switch Axe motions or Item Box menu assets. To uninstall, select Guild Style, close the game and move `mods/RiseSwitchAxe` out of the mods folder.

All 20 scripted Tigrex tests triggered the counter without a stun during the counter window. Tests covered rock throws, close and distant roars, and charged roars in single-player training on Windows Recomp 0.22.2 with Forge 2.0.0 and ARC-Trimmed. Full, physical controllers, high pre-existing stun buildup, Android and multiplayer were not separately tested.

[构建说明 / Build instructions](BUILD.md) · [许可范围 / License scope](NOTICE.md) · [MulanPSL-2.0](LICENSE)
