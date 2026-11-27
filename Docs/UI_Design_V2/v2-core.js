/* CleanSoftTissue UI Design V2 - Portable Data, SVG Iconography & Interactive Engine */
(function (global) {
  'use strict';

  /* ==================== 1. 定制游戏级 SVG 矢量图标库 (零系统 Emoji) ==================== */
  var ICONS = {
    // 左侧四主按钮专属图标
    navHome: '<svg viewBox="0 0 36 36" fill="none"><path d="M5 24 L14 11 L20 19 L25 13 L32 24 Z" stroke="currentColor" stroke-width="2" stroke-linejoin="round"/><path d="M9 28 Q18 24 27 28" stroke="currentColor" stroke-width="2" stroke-linecap="round"/><circle cx="24" cy="8" r="3" stroke="currentColor" stroke-width="1.8"/></svg>',
    navLoadout: '<svg viewBox="0 0 36 36" fill="none"><path d="M18 4 L23 11 L20 26 L18 32 L16 26 L13 11 Z" stroke="currentColor" stroke-width="2" stroke-linejoin="round"/><path d="M11 23 L25 23" stroke="currentColor" stroke-width="2.2" stroke-linecap="round"/><circle cx="18" cy="14" r="2" fill="currentColor"/></svg>',
    navBattle: '<svg viewBox="0 0 36 36" fill="none"><path d="M7 29 L26 10 M21 8 L28 8 L28 15" stroke="currentColor" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"/><path d="M29 29 L10 10 M15 8 L8 8 L8 15" stroke="currentColor" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"/><path d="M9 23 L13 27 M27 23 L23 27" stroke="currentColor" stroke-width="2"/></svg>',
    navCodex: '<svg viewBox="0 0 36 36" fill="none"><path d="M8 7 H27 V29 H8 Z" stroke="currentColor" stroke-width="2"/><path d="M13 7 V29" stroke="currentColor" stroke-width="1.8"/><path d="M8 13 H13 M8 18 H13 M8 23 H13" stroke="currentColor" stroke-width="1.6"/><path d="M17 13 H23 M17 18 H23 M17 23 H21" stroke="currentColor" stroke-width="1.8" stroke-linecap="round"/></svg>',

    // 古铜祥云锁 (替代丑陋的 emoji 锁)
    bronzeLock: '<svg viewBox="0 0 48 48" fill="none"><path d="M16 21 V15 C16 10.5 19.5 7 24 7 C28.5 7 32 10.5 32 15 V21" stroke="currentColor" stroke-width="3" stroke-linecap="round"/><path d="M10 21 H38 L35 41 H13 Z" stroke="currentColor" stroke-width="2.8" fill="rgba(0,0,0,0.28)" stroke-linejoin="round"/><circle cx="24" cy="29" r="3" fill="currentColor"/><path d="M24 32 V36" stroke="currentColor" stroke-width="2.4" stroke-linecap="round"/><path d="M14 26 Q18 24 20 26 M28 26 Q30 24 34 26" stroke="currentColor" stroke-width="1.6" stroke-linecap="round"/></svg>',

    // 6件装备专属古风器物图标
    eqSword: '<svg viewBox="0 0 48 48" fill="none"><path d="M38 8 L20 26 L16 32 L22 28 L40 10 Z" stroke="currentColor" stroke-width="2.2" fill="rgba(255,255,255,0.12)"/><path d="M14 24 L24 34" stroke="currentColor" stroke-width="3" stroke-linecap="round"/><path d="M16 32 L10 38" stroke="currentColor" stroke-width="3" stroke-linecap="round"/><circle cx="9" cy="39" r="2.5" fill="currentColor"/></svg>',
    eqCrown: '<svg viewBox="0 0 48 48" fill="none"><path d="M10 34 L13 18 L20 24 L24 11 L28 24 L35 18 L38 34 Z" stroke="currentColor" stroke-width="2.2" stroke-linejoin="round" fill="rgba(255,255,255,0.12)"/><path d="M12 37 H36" stroke="currentColor" stroke-width="2.5" stroke-linecap="round"/><circle cx="24" cy="25" r="3" fill="currentColor"/></svg>',
    eqRobe: '<svg viewBox="0 0 48 48" fill="none"><path d="M16 10 L24 17 L32 10 L40 16 L36 25 L32 23 L34 39 H14 L16 23 L12 25 L8 16 Z" stroke="currentColor" stroke-width="2.2" stroke-linejoin="round" fill="rgba(255,255,255,0.12)"/><path d="M24 17 L20 39 M16 26 H32" stroke="currentColor" stroke-width="1.8"/></svg>',
    eqJade: '<svg viewBox="0 0 48 48" fill="none"><circle cx="24" cy="22" r="11" stroke="currentColor" stroke-width="2.5" fill="rgba(255,255,255,0.12)"/><circle cx="24" cy="22" r="4" stroke="currentColor" stroke-width="2"/><path d="M24 7 V11 M24 33 V42 M20 37 L24 42 L28 37" stroke="currentColor" stroke-width="2" stroke-linecap="round"/></svg>',
    eqBoots: '<svg viewBox="0 0 48 48" fill="none"><path d="M15 11 H26 V26 L36 30 C38 31 39 34 37 36 H13 V11 Z" stroke="currentColor" stroke-width="2.2" stroke-linejoin="round" fill="rgba(255,255,255,0.12)"/><path d="M17 20 Q23 18 26 21 M15 32 H35" stroke="currentColor" stroke-width="1.8"/></svg>',
    eqRelic: '<svg viewBox="0 0 48 48" fill="none"><ellipse cx="24" cy="18" rx="12" ry="4" stroke="currentColor" stroke-width="2.2"/><path d="M12 18 C11 29 16 35 24 35 C32 35 37 29 36 18" stroke="currentColor" stroke-width="2.2" fill="rgba(255,255,255,0.12)"/><path d="M16 34 L14 40 M32 34 L34 40 M24 35 V41" stroke="currentColor" stroke-width="2.4" stroke-linecap="round"/><path d="M20 11 Q24 6 28 11" stroke="currentColor" stroke-width="2" stroke-linecap="round"/></svg>',

    // 6门功法专属古风图腾
    skSword: '<svg viewBox="0 0 64 64" fill="none"><circle cx="32" cy="32" r="24" stroke="currentColor" stroke-width="1.6" stroke-dasharray="5 4"/><path d="M18 46 L46 18 M35 16 L48 16 L48 29" stroke="currentColor" stroke-width="2.8" stroke-linecap="round" stroke-linejoin="round"/><path d="M16 26 Q32 10 48 26 Q32 48 16 26 Z" stroke="currentColor" stroke-width="1.8" opacity="0.7"/></svg>',
    skWind: '<svg viewBox="0 0 64 64" fill="none"><path d="M12 24 H38 C44 24 46 16 40 14 C35 12 32 17 34 20" stroke="currentColor" stroke-width="2.6" stroke-linecap="round"/><path d="M10 34 H48 C54 34 56 42 50 45 C45 47 42 42 44 39" stroke="currentColor" stroke-width="2.6" stroke-linecap="round"/><path d="M18 44 H34" stroke="currentColor" stroke-width="2.4" stroke-linecap="round"/></svg>',
    skThunder: '<svg viewBox="0 0 64 64" fill="none"><circle cx="32" cy="32" r="23" stroke="currentColor" stroke-width="1.8"/><path d="M35 12 L20 34 H32 L27 52 L44 28 H32 Z" stroke="currentColor" stroke-width="2.4" fill="rgba(255,255,255,0.16)" stroke-linejoin="round"/></svg>',
    skLotus: '<svg viewBox="0 0 64 64" fill="none"><path d="M32 14 C25 24 25 36 32 46 C39 36 39 24 32 14 Z" stroke="currentColor" stroke-width="2.2" fill="rgba(255,255,255,0.12)"/><path d="M32 46 C20 42 13 32 16 22 C23 26 28 34 32 46 Z" stroke="currentColor" stroke-width="2"/><path d="M32 46 C44 42 51 32 48 22 C41 26 36 34 32 46 Z" stroke="currentColor" stroke-width="2"/><path d="M18 50 Q32 45 46 50" stroke="currentColor" stroke-width="2.2" stroke-linecap="round"/></svg>',
    skFlame: '<svg viewBox="0 0 64 64" fill="none"><path d="M33 11 C39 21 48 26 46 39 C44 48 37 53 31 53 C21 53 16 45 18 35 C19 29 24 25 25 19 C28 24 30 22 33 11 Z" stroke="currentColor" stroke-width="2.4" fill="rgba(255,255,255,0.12)" stroke-linejoin="round"/><path d="M32 48 C27 48 25 43 27 38 C29 34 33 32 34 27 C37 33 40 37 38 43 C37 46 35 48 32 48 Z" stroke="currentColor" stroke-width="1.8"/></svg>',
    skVoid: '<svg viewBox="0 0 64 64" fill="none"><circle cx="32" cy="32" r="22" stroke="currentColor" stroke-width="2.2"/><path d="M32 10 A11 11 0 0 1 32 32 A11 11 0 0 0 32 54" stroke="currentColor" stroke-width="2.2"/><circle cx="32" cy="21" r="3" fill="currentColor"/><circle cx="32" cy="43" r="3" stroke="currentColor" stroke-width="2"/></svg>',

    // 剑气斩击特效 SVG
    slashVfx: '<svg viewBox="0 0 360 220" fill="none"><path d="M22 186 Q156 88 338 24 Q205 112 58 202 Z" fill="currentColor" opacity="0.92"/><path d="M60 40 Q188 118 320 176 Q178 134 42 58 Z" fill="currentColor" opacity="0.58"/></svg>'
  };

  /* ==================== 2. 游戏真实美术与玩法配置库 (纯相对路径) ==================== */
  var DATA = {
    player: {
      name: '无名剑修',
      sect: '太清宗 · 剑阁真传',
      realm: '筑基 · 三层',
      days: 213,
      power: 12480,
      sprite: '../../Content/Art/frames/players/140501/idle/0000.png',
      stats: [
        { k: '攻击', v: '2,400', hi: true },
        { k: '气血', v: '12,000', hi: true },
        { k: '防御', v: '860' },
        { k: '速度', v: '320', hi: true },
        { k: '暴击', v: '18.5%' },
        { k: '暴伤', v: '165%' },
        { k: '连击', v: '12.0%' },
        { k: '闪避', v: '8.0%' },
        { k: '击晕', v: '6.5%' },
        { k: '最终增伤', v: '+14%' },
        { k: '最终减伤', v: '+9%' },
        { k: '宗门威望', v: '2,140' }
      ]
    },

    // 玩家当前装备 (6件器物)
    equipment: [
      { id: 'eq1', slot: '本命飞剑', name: '青莲断岳古剑', rarity: '仙品', lv: '+12', icon: 'eqSword', mainStat: '攻击 +1,180', affixes: ['暴击率 +6.5%', '剑诀技能伤害 +18%'], lore: '采昆仑青玉铁百炼而成, 剑鸣如泉, 斩妖时携青莲剑气.' },
      { id: 'eq2', slot: '道冠', name: '太清紫金芙蓉冠', rarity: '灵品', lv: '+9', icon: 'eqCrown', mainStat: '气血 +3,400', affixes: ['速度 +42', '开局灵气 +1'], lore: '太清内门真传冠冕, 聚顶上三花, 令行气序轴先发制人.' },
      { id: 'eq3', slot: '法衣', name: '流云玄鹤道氅', rarity: '灵品', lv: '+10', icon: 'eqRobe', mainStat: '防御 +420', affixes: ['最终减伤 +6%', '闪避率 +4%'], lore: '织入冰蚕仙丝与鹤羽灵纹, 可卸去三成妖火重击.' },
      { id: 'eq4', slot: '玉佩', name: '沧溟聚灵古玉', rarity: '仙品', lv: '+11', icon: 'eqJade', mainStat: '速度 +78', affixes: ['暴击伤害 +24%', '洞府吐纳速率 +15%'], lore: '传自东海龙窟的暖玉佩, 昼夜自引天地灵脉.' },
      { id: 'eq5', slot: '云履', name: '踏雪追风仙履', rarity: '玄品', lv: '+8', icon: 'eqBoots', mainStat: '气血 +2,100', affixes: ['连击率 +5%', '行动速度 +28'], lore: '步踏罡斗而不染尘埃, 令身法轻若飞燕.' },
      { id: 'eq6', slot: '本命法宝', name: '九霄乾坤玄鼎', rarity: '仙品', lv: '+12', icon: 'eqRelic', mainStat: '攻击 +640 · 气血 +2,800', affixes: ['最终增伤 +9%', '回合末回血 4%'], lore: '丹器双修镇山之宝, 内蕴乾坤火种, 攻守兼备.' }
    ],

    // 灵宠库 (全部对接项目真实 PNG)
    pets: [
      { id: 'p1', name: '涂山白狐', rarity: '仙品', owned: true, speed: 260, power: 2420, icon: '../../Content/Art/icons/pets/111001.png', full: '../../Content/Art/frames/pets/111001/stand/0000.png', skill: '九尾狐火', dmg: 1520, tag: '追击爆发', bonus: '攻击 +4%', desc: '每2回合引青丘狐火追击敌方单体, 造成160%攻击灵伤并附加灼印.', lore: '生于青丘云巅之灵狐, 性聪慧, 喜伏于剑修肩头同听松风.' },
      { id: 'p2', name: '焚天朱雀', rarity: '仙品', owned: true, speed: 285, power: 2860, icon: '../../Content/Art/icons/pets/115003.png', full: '../../Content/Art/icons/pets/115003.png', skill: '南明离火羽', dmg: 1840, tag: '暴击灼烧', bonus: '暴伤 +8%', desc: '降下离火凤羽灼烧敌阵, 暴击时额外引爆目标6%最大气血.', lore: '浴南明离火而生, 振翅间赤焰漫天, 乃一切阴邪克星.' },
      { id: 'p3', name: '苍玉瑞麟', rarity: '仙品', owned: true, speed: 240, power: 2680, icon: '../../Content/Art/icons/pets/115005.png', full: '../../Content/Art/icons/pets/115005.png', skill: '碧火镇岳踏', dmg: 1620, tag: '破甲增伤', bonus: '增伤 +5%', desc: '踏碎敌方护体罡气, 使目标2回合内防御降低25%.', lore: '麟角如沧玉, 步生青莲灵焰, 唯大德剑修方可得其垂青.' },
      { id: 'p4', name: '碧海应龙', rarity: '灵品', owned: true, speed: 250, power: 2350, icon: '../../Content/Art/icons/pets/114001.png', full: '../../Content/Art/icons/pets/114001.png', skill: '沧溟怒涛', dmg: 1480, tag: '减速控场', bonus: '速度 +20', desc: '唤东海狂澜冲刷敌军, 击退目标行动队列进度18%.', lore: '兴云布雨之古龙, 鳞甲泛寒潭冰泽, 一吼可断江流.' },
      { id: 'p5', name: '瑞兽白泽', rarity: '灵品', owned: true, speed: 225, power: 2180, icon: '../../Content/Art/icons/pets/113001.png', full: '../../Content/Art/icons/pets/113001.png', skill: '通晓万物诀', dmg: 1220, tag: '护盾净衣', bonus: '气血 +6%', desc: '识破妖魔破绽, 为主角附加12%最大气血护盾并驱散减益.', lore: '昆仑神兽, 通人言而知鬼神情状, 所至之处百邪退避.' },
      { id: 'p6', name: '幽冥紫麟', rarity: '仙品', owned: false, speed: 270, power: 2940, icon: '../../Content/Art/icons/pets/116001.png', full: '../../Content/Art/icons/pets/116001.png', skill: '九幽紫电踏', dmg: 1920, tag: '雷劫重击', bonus: '连击 +5%', desc: '引九幽紫雷劈落敌首, 有30%概率令目标陷入击晕.', lore: '镇守幽泉深渊的太古魔麟, 需荡平幽泉地宫方可收服.' }
    ],

    // 精怪库 (全部对接项目真实全身动画帧 PNG!)
    occultisms: [
      { id: 'o1', name: '梨园凤扇灵', rarity: '仙品', owned: true, power: 1980, icon: '../../Content/Art/icons/occultisms/123003.png', full: '../../Content/Art/frames/occultisms/123003/idle/0000.png', skill: '凤羽惊鸿扇', tag: '先手提速', bonus: '速度 +35', desc: '一扇起清风, 战斗首回合提升我方全体20%速度并增加12%暴击.', lore: '昔年梨园名伶执金凤扇悟道所化, 顾盼生姿, 扇动风云.' },
      { id: 'o2', name: '香炉锦绣灵', rarity: '仙品', owned: true, power: 1860, icon: '../../Content/Art/icons/occultisms/122004.png', full: '../../Content/Art/frames/occultisms/122004/idle/0000.png', skill: '沉香织云障', tag: '回春护体', bonus: '减伤 +4%', desc: '自博山莲炉袅袅升起, 每回合恢复主角8%气血并织就锦绣免伤盾.', lore: '古殿铜炉中百年沉香凝成绣娘灵相, 针线所过, 伤痕立愈.' },
      { id: 'o3', name: '福禄赐财君', rarity: '灵品', owned: true, power: 1720, icon: '../../Content/Art/icons/occultisms/123002.png', full: '../../Content/Art/frames/occultisms/123002/idle/0000.png', skill: '翡翠如意咒', tag: '洞府增产', bonus: '灵石产出 +15%', desc: '挥碧玉如意赐福, 我方每次暴击有概率追加一次额外攻击.', lore: '笑口常开之福德山灵, 手持翡翠如意, 最喜广结善缘.' },
      { id: 'o4', name: '玄羽夜枭灵', rarity: '灵品', owned: true, power: 1680, icon: '../../Content/Art/icons/occultisms/121004.png', full: '../../Content/Art/frames/occultisms/121004/idle/0000.png', skill: '玄翎洞察', tag: '暴伤连击', bonus: '暴击 +4%', desc: '静夜垂目听风, 锁定敌方要害使主角连击率提升14%.', lore: '栖于太清古钟之上的夜枭灵童, 双目微阖却洞穿万里妖气.' },
      { id: 'o5', name: '五谷灵厨童', rarity: '玄品', owned: true, power: 1420, icon: '../../Content/Art/icons/occultisms/122001.png', full: '../../Content/Art/frames/occultisms/122001/idle/0000.png', skill: '仙米百味羹', tag: '气血上限', bonus: '气血 +5%', desc: '进战斗时令我方最大生命值提升12%, 并免疫首回合击晕.', lore: '坐于百丈粗瓷灵碗之中, 持木勺调和五谷精气, 憨态可掬.' },
      { id: 'o6', name: '大孔雀明王', rarity: '仙品', owned: false, power: 3200, icon: '../../Content/Art/icons/occultisms/124002.png', full: '../../Content/Art/frames/occultisms/124002/idle/0000.png', skill: '五色神光大阵', tag: '镇山妖王', bonus: '全属性 +6%', desc: '三头六臂展开孔雀明王光轮, 吞噬敌方增益并反震280%法相重击.', lore: '寒潭石窟终极镇守尊者, 身后孔雀羽光轮蕴含先天五行之力.' },
      { id: 'o7', name: '赤蕈山灵', rarity: '玄品', owned: false, power: 1360, icon: '../../Content/Art/icons/occultisms/121001.png', full: '../../Content/Art/frames/occultisms/121001/idle/0000.png', skill: '红伞毒雾', tag: '持续毒伤', bonus: '闪避 +4%', desc: '散播林间菌孢迷雾, 降低敌方命中并持续扣血.', lore: '隐居迷雾竹海深处的红伞蘑菇精, 怯生生藏在玄布围巾之后.' }
    ],

    // 功法库 (定制矢量图腾, 无外部破图)
    techniques: [
      { id: 't1', name: '青莲断岳剑诀', rarity: '仙品', owned: true, power: 1850, iconKey: 'skSword', cd: '冷却 2 回合', dmg: 2680, tag: '剑修绝技', bonus: '攻击 +6%', desc: '化青莲剑罡劈山断岳, 对敌首造成240%攻击高额伤害并附带破甲.', lore: '太清剑阁镇派剑典, 传闻大成时一剑可分沧海.' },
      { id: 't2', name: '太清御风心经', rarity: '灵品', owned: true, power: 1460, iconKey: 'skWind', cd: '被动 / 冷却 3 回合', dmg: 1920, tag: '身法拉条', bonus: '速度 +28', desc: '引清风托身, 攻击后自身立即提前25%行动队列路程.', lore: '列子御风之道化入剑步, 令对手难触衣角.' },
      { id: 't3', name: '九霄神雷诀', rarity: '仙品', owned: true, power: 1940, iconKey: 'skThunder', cd: '冷却 3 回合', dmg: 2920, tag: '天雷击晕', bonus: '暴伤 +12%', desc: '召九霄紫雷轰击妖王, 造成260%雷法伤害并有35%几率击晕1回合.', lore: '引渡劫天威入掌中, 雷声所至, 诸邪辟易.' },
      { id: 't4', name: '青莲净世障', rarity: '灵品', owned: true, power: 1520, iconKey: 'skLotus', cd: '冷却 3 回合', dmg: 1560, tag: '护盾反击', bonus: '防御 +120', desc: '凝聚十二品青莲护体, 吸收18%最大气血伤害并反弹三成.', lore: '静坐莲台观沧海, 任敌狂风暴雨, 自岿然不动.' },
      { id: 't5', name: '离火焚天真诀', rarity: '仙品', owned: true, power: 1890, iconKey: 'skFlame', cd: '冷却 2 回合', dmg: 2540, tag: '业火连灼', bonus: '最终增伤 +5%', desc: '以丹火炼剑, 叠加三层离火灼烧, 每回合灼伤敌方最大气血.', lore: '融南明离火入剑意, 烈焰所过寸草不生.' },
      { id: 't6', name: '太虚混元道典', rarity: '仙品', owned: false, power: 2400, iconKey: 'skVoid', cd: '终极秘典', dmg: 3400, tag: '阴阳逆转', bonus: '全属性 +8%', desc: '逆转阴阳五行, 吸收敌方半数攻防化为己用.', lore: '太清祖师羽化前遗留的秘卷, 尚藏于太虚神阙深处.' }
    ],

    boss: {
      name: '大孔雀明王',
      petName: '幽冥紫麟',
      maxHp: 11200,
      speed: 210,
      petSpeed: 180,
      power: 12100,
      sprite: '../../Content/Art/frames/occultisms/124002/idle/0000.png',
      icon: '../../Content/Art/icons/occultisms/124002.png',
      petIcon: '../../Content/Art/icons/pets/116001.png'
    }
  };

  /* ==================== 3. 实时环境粒子 Canvas (四套风格专属氛围 + 典藏水墨涟漪) ==================== */
  function startParticles(canvas, mode) {
    if (!canvas) return;
    var ctx = canvas.getContext('2d');
    var W = canvas.width = 1920;
    var H = canvas.height = 1080;
    var isQianli = mode === 'qianliMaster';
    var count = mode === 'embers' ? 56 : (isQianli ? 48 : 42);
    var pts = [];
    var ripples = [];

    for (var i = 0; i < count; i++) {
      pts.push({
        x: Math.random() * W,
        y: Math.random() * H,
        r: 1.8 + Math.random() * 4.5,
        vx: (mode === 'bambooInk' || isQianli ? -0.45 - Math.random() * 0.65 : (Math.random() - 0.5) * 0.5),
        vy: (mode === 'embers' ? -0.6 - Math.random() * 1.1 : (mode === 'jadeLight' ? -0.35 - Math.random() * 0.6 : 0.22 + Math.random() * 0.48)),
        a: 0.22 + Math.random() * 0.58,
        rot: Math.random() * Math.PI * 2,
        vrot: (Math.random() - 0.5) * 0.025,
        c: Math.random()
      });
    }

    // 典藏千里江山版: 点击画卷绽放淡墨涟漪
    if (isQianli) {
      var stageEl = canvas.parentElement;
      if (stageEl) {
        stageEl.addEventListener('mousedown', function (ev) {
          var rect = stageEl.getBoundingClientRect();
          if (!rect.width || !rect.height) return;
          ripples.push({
            x: ((ev.clientX - rect.left) / rect.width) * W,
            y: ((ev.clientY - rect.top) / rect.height) * H,
            r: 8,
            maxR: 92 + Math.random() * 45,
            a: 0.36
          });
        });
      }
    }

    function frame() {
      ctx.clearRect(0, 0, W, H);
      for (var i = 0; i < pts.length; i++) {
        var p = pts[i];
        p.x += p.vx;
        p.y += p.vy;
        p.rot += p.vrot;
        if (p.y < -20) { p.y = H + 20; p.x = Math.random() * W; }
        if (p.y > H + 20) { p.y = -20; p.x = Math.random() * W; }
        if (p.x < -20) p.x = W + 20;
        if (p.x > W + 20) p.x = -20;

        ctx.save();
        ctx.translate(p.x, p.y);
        ctx.rotate(p.rot);
        ctx.globalAlpha = p.a;

        if (mode === 'goldleaf') {
          ctx.fillStyle = p.c > 0.35 ? '#DFAC42' : '#C83E2B';
          ctx.fillRect(-p.r, -p.r * 0.55, p.r * 2, p.r * 1.1);
        } else if (mode === 'embers') {
          var g = ctx.createRadialGradient(0, 0, 0, 0, 0, p.r * 2.2);
          g.addColorStop(0, p.c > 0.4 ? '#FFE299' : '#FF5A42');
          g.addColorStop(1, 'rgba(255,90,66,0)');
          ctx.fillStyle = g;
          ctx.beginPath(); ctx.arc(0, 0, p.r * 2.2, 0, Math.PI * 2); ctx.fill();
        } else if (mode === 'bambooInk' || isQianli) {
          if (isQianli && p.c > 0.72) {
            // 洒金冷金笺微光金屑
            ctx.fillStyle = '#C99E48';
            ctx.beginPath(); ctx.arc(0, 0, p.r * 0.55, 0, Math.PI * 2); ctx.fill();
          } else {
            // 宋画青绿竹叶与淡墨飞叶
            ctx.fillStyle = p.c > 0.38 ? '#1F635E' : '#252E30';
            ctx.beginPath();
            ctx.ellipse(0, 0, p.r * 3.1, p.r * 0.68, 0, 0, Math.PI * 2);
            ctx.fill();
          }
        } else {
          var g2 = ctx.createRadialGradient(0, 0, 0, 0, 0, p.r * 2.4);
          g2.addColorStop(0, p.c > 0.4 ? '#FFFFFF' : '#7EE5D8');
          g2.addColorStop(1, 'rgba(126,229,216,0)');
          ctx.fillStyle = g2;
          ctx.beginPath(); ctx.arc(0, 0, p.r * 2.4, 0, Math.PI * 2); ctx.fill();
        }
        ctx.restore();
      }

      // 水墨点击涟漪渲染
      for (var k = ripples.length - 1; k >= 0; k--) {
        var rp = ripples[k];
        rp.r += 2.6;
        rp.a *= 0.94;
        if (rp.r >= rp.maxR || rp.a < 0.015) {
          ripples.splice(k, 1);
          continue;
        }
        ctx.save();
        ctx.globalAlpha = rp.a;
        ctx.strokeStyle = '#1A5C5C';
        ctx.lineWidth = 2.2;
        ctx.beginPath();
        ctx.arc(rp.x, rp.y, rp.r, 0, Math.PI * 2);
        ctx.stroke();
        ctx.strokeStyle = 'rgba(186,50,38,0.45)';
        ctx.lineWidth = 1;
        ctx.beginPath();
        ctx.arc(rp.x, rp.y, rp.r * 0.68, 0, Math.PI * 2);
        ctx.stroke();
        ctx.restore();
      }
      requestAnimationFrame(frame);
    }
    requestAnimationFrame(frame);
  }

  /* ==================== 4. 统一四页交互控制器 (洞府 / 装备功法灵宠 / 战斗布阵+实战 / 图鉴) ==================== */
  function boot(cfg) {
    // 为通用新增交互组件注入低优先级兜底样式, 便于各方案独立覆写美化
    var baseCss = document.createElement('style');
    baseCss.textContent =
      '.cdx-hero-frame{position:relative;}' +
      '.cdx-eye-btn{position:absolute;right:12px;bottom:10px;padding:6px 14px;cursor:pointer;font-family:var(--serif);font-size:13px;background:rgba(18,28,30,0.78);color:#F6EFE2;border:1px solid rgba(255,255,255,0.35);transition:all 0.2s;z-index:8;}' +
      '.cdx-eye-btn:hover{background:#BA3226;border-color:#F6D27B;}' +
      '.full-art-mode .cdx-info{opacity:0.08;pointer-events:none;transition:opacity 0.25s;}' +
      '.full-art-mode .cdx-big-img{transform:scale(1.26) translateY(38px)!important;animation:none!important;transition:transform 0.3s;}';
    document.head.insertBefore(baseCss, document.head.firstChild);

    var params = new URLSearchParams(window.location.search);
    if (params.get('chromeless') === '1') {
      document.body.classList.add('chromeless');
    }

    // 1920x1080 舞台等比自适应
    var viewport = document.getElementById('viewport');
    var stageWrap = document.getElementById('stageWrap');
    function fit() {
      var pad = document.body.classList.contains('chromeless') ? 0 : 28;
      var s = Math.min((viewport.clientWidth - pad) / 1920, (viewport.clientHeight - pad) / 1080);
      stageWrap.style.transform = 'translate(-50%, -50%) scale(' + s + ')';
      var st = document.getElementById('scaleTxt');
      if (st) st.textContent = '1920×1080 缩放 ' + (s * 100).toFixed(1) + '%';
    }
    window.addEventListener('resize', fit);
    fit();

    // 粒子启动
    startParticles(document.getElementById('ambientCanvas'), cfg.particleMode || 'goldleaf');

    // 状态仓库 (真实联动布阵 -> 战斗内)
    var state = {
      view: 'home',
      battleMode: 'prep', // 'prep' | 'combat'
      prepTab: 'pets',    // 'pets' | 'techniques' | 'occultisms'
      codexTab: 'pets',   // 'pets' | 'occultisms' | 'techniques'
      exp: 4850,
      maxExp: 7820,
      stone: 12480,
      bagClaimed: false,
      selectedPetId: 'p1',
      selectedTechIds: ['t1', 't3'],
      selectedOccIds: ['o1', 'o2'],
      codexSelectedId: 'p1',
      loadoutInspect: { type: 'eq', id: 'eq1' }
    };

    function byId(list, id) {
      for (var i = 0; i < list.length; i++) if (list[i].id === id) return list[i];
      return list[0];
    }

    function computeLineupPower() {
      var p = byId(DATA.pets, state.selectedPetId);
      var t0 = byId(DATA.techniques, state.selectedTechIds[0]);
      var t1 = byId(DATA.techniques, state.selectedTechIds[1]);
      var o0 = byId(DATA.occultisms, state.selectedOccIds[0]);
      var o1 = byId(DATA.occultisms, state.selectedOccIds[1]);
      return 4800 + p.power + t0.power + t1.power + o0.power + o1.power;
    }

    function rarityClass(r) {
      return r === '仙品' ? 'rar-gold' : (r === '灵品' ? 'rar-jade' : 'rar-blue');
    }

    // --- 切换四大主界面 ---
    function switchView(v) {
      if (['home', 'loadout', 'battle', 'codex'].indexOf(v) < 0) return;
      state.view = v;
      document.querySelectorAll('.view').forEach(function (el) { el.classList.remove('on'); });
      var target = document.getElementById('view-' + v);
      if (target) target.classList.add('on');
      document.querySelectorAll('[data-view]').forEach(function (el) {
        el.classList.toggle('active', el.dataset.view === v);
      });
      if (cfg.onViewChange) cfg.onViewChange(v);
      if (v === 'loadout') renderLoadout();
      if (v === 'battle') { renderPrep(); syncCombatLineupVisuals(); }
      if (v === 'codex') renderCodex();
    }

    document.querySelectorAll('[data-view]').forEach(function (el) {
      el.addEventListener('click', function () { switchView(el.dataset.view); });
    });
    document.querySelectorAll('[data-goto]').forEach(function (el) {
      el.addEventListener('click', function () {
        var dest = el.dataset.goto;
        if (dest === 'battle-combat') {
          switchView('battle');
          setBattleSubMode('combat');
        } else {
          switchView(dest);
        }
      });
    });

    window.addEventListener('message', function (ev) {
      if (!ev.data) return;
      if (ev.data.type === 'setView') {
        if (ev.data.view === 'battle-combat') {
          switchView('battle');
          setBattleSubMode('combat');
        } else {
          switchView(ev.data.view);
          if (ev.data.view === 'battle') setBattleSubMode('prep');
        }
      }
    });

    // --- 页面 1: 洞府挂机交互 ---
    function updateHomeExp() {
      var pct = Math.min(100, Math.round((state.exp / state.maxExp) * 100));
      var expEl = document.getElementById('homeExpNum');
      var pctEl = document.getElementById('homePctNum');
      var barEl = document.getElementById('homeExpBar');
      var arcEl = document.getElementById('homeQiArc');
      if (expEl) expEl.textContent = state.exp.toLocaleString('en-US');
      if (pctEl) pctEl.textContent = pct + '%';
      if (barEl) barEl.style.width = pct + '%';
      if (arcEl) {
        var circ = parseFloat(arcEl.dataset.circ || '1500');
        arcEl.setAttribute('stroke-dasharray', Math.round((circ * pct) / 100) + ' ' + circ);
      }
    }
    var btnCult = document.getElementById('btnHomeCultivate');
    if (btnCult) {
      btnCult.addEventListener('click', function () {
        state.exp = state.exp >= state.maxExp ? 1200 : Math.min(state.maxExp, state.exp + 720);
        updateHomeExp();
        var burst = document.getElementById('homeQiBurst');
        if (burst) {
          burst.textContent = state.exp >= state.maxExp ? '✦ 气海圆满 · 可破筑基! ✦' : '+720 精纯修为';
          burst.classList.remove('pop');
          void burst.offsetWidth;
          burst.classList.add('pop');
        }
      });
    }
    var btnClaim = document.getElementById('btnHomeClaim');
    if (btnClaim) {
      btnClaim.addEventListener('click', function () {
        if (state.bagClaimed) return;
        state.bagClaimed = true;
        state.stone += 840;
        var stEl = document.getElementById('globalStone');
        if (stEl) stEl.textContent = state.stone.toLocaleString('en-US');
        var rewardEl = document.getElementById('homeBagReward');
        if (rewardEl) rewardEl.textContent = '已纳乾坤';
        btnClaim.textContent = '已领讫';
        btnClaim.disabled = true;
      });
    }
    // 真实放置挂机缓慢自增
    setInterval(function () {
      if (state.exp < state.maxExp) {
        state.exp = Math.min(state.maxExp, state.exp + 12);
        updateHomeExp();
      }
    }, 2200);
    updateHomeExp();

    // --- 页面 2: 仙途 (查看当前装备 + 功法 + 灵宠 + 属性) ---
    function renderLoadout() {
      var eqLeft = document.getElementById('loadoutEqLeft');
      var eqRight = document.getElementById('loadoutEqRight');
      if (eqLeft && eqRight) {
        var leftHtml = '', rightHtml = '';
        DATA.equipment.forEach(function (eq, idx) {
          var sel = state.loadoutInspect.type === 'eq' && state.loadoutInspect.id === eq.id ? ' selected' : '';
          var html = '<div class="eq-slot ' + rarityClass(eq.rarity) + sel + '" data-inspect-type="eq" data-inspect-id="' + eq.id + '">' +
            '<div class="eq-ico">' + ICONS[eq.icon] + '</div>' +
            '<div class="eq-meta"><div class="eq-slot-lbl">' + eq.slot + ' <em>' + eq.lv + '</em></div><div class="eq-name">' + eq.name + '</div><div class="eq-stat">' + eq.mainStat + '</div></div>' +
            '<span class="rar-tag ' + rarityClass(eq.rarity) + '">' + eq.rarity + '</span>' +
          '</div>';
          if (idx < 3) leftHtml += html; else rightHtml += html;
        });
        eqLeft.innerHTML = leftHtml;
        eqRight.innerHTML = rightHtml;
      }

      var techHost = document.getElementById('loadoutTechList');
      if (techHost) {
        techHost.innerHTML = state.selectedTechIds.concat(['t2']).map(function (tid, idx) {
          var t = byId(DATA.techniques, tid);
          var sel = state.loadoutInspect.type === 'tech' && state.loadoutInspect.id === t.id ? ' selected' : '';
          return '<div class="mini-card ' + rarityClass(t.rarity) + sel + '" data-inspect-type="tech" data-inspect-id="' + t.id + '">' +
            '<div class="mini-svg">' + ICONS[t.iconKey] + '</div>' +
            '<div class="mini-info"><div class="mini-sub">' + (idx === 2 ? '主修心法' : '装配绝技') + ' · ' + t.rarity + '</div><div class="mini-name">' + t.name + '</div><div class="mini-desc">' + t.tag + ' · ' + t.bonus + '</div></div>' +
          '</div>';
        }).join('');
      }

      var petHost = document.getElementById('loadoutPetList');
      if (petHost) {
        var mainPet = byId(DATA.pets, state.selectedPetId);
        var subPet = byId(DATA.pets, state.selectedPetId === 'p2' ? 'p3' : 'p2');
        petHost.innerHTML = [
          { pet: mainPet, role: '主战灵宠' },
          { pet: subPet, role: '随行助阵' }
        ].map(function (entry) {
          var p = entry.pet;
          var sel = state.loadoutInspect.type === 'pet' && state.loadoutInspect.id === p.id ? ' selected' : '';
          return '<div class="mini-card ' + rarityClass(p.rarity) + sel + '" data-inspect-type="pet" data-inspect-id="' + p.id + '">' +
            '<img class="mini-img" src="' + p.icon + '" alt="' + p.name + '">' +
            '<div class="mini-info"><div class="mini-sub">' + entry.role + ' · 速 ' + p.speed + '</div><div class="mini-name">' + p.name + '</div><div class="mini-desc">' + p.skill + ' · ' + p.tag + '</div></div>' +
          '</div>';
        }).join('');
      }

      var statHost = document.getElementById('loadoutStats');
      if (statHost) {
        statHost.innerHTML = DATA.player.stats.slice(0, 8).map(function (s) {
          return '<div class="stat-pill' + (s.hi ? ' hi' : '') + '"><span>' + s.k + '</span><b>' + s.v + '</b></div>';
        }).join('');
      }

      // 渲染底部器物/功法/灵宠鉴赏详情栏
      var insp = document.getElementById('loadoutInspectBar');
      if (insp) {
        var title = '', sub = '', body = '', badge = '';
        if (state.loadoutInspect.type === 'eq') {
          var eq = byId(DATA.equipment, state.loadoutInspect.id);
          title = eq.name + ' (' + eq.lv + ')';
          sub = eq.slot + ' · ' + eq.mainStat + ' · ' + eq.affixes.join(' / ');
          body = eq.lore;
          badge = eq.rarity;
        } else if (state.loadoutInspect.type === 'tech') {
          var t = byId(DATA.techniques, state.loadoutInspect.id);
          title = '【功法】' + t.name;
          sub = t.cd + ' · ' + t.tag + ' · ' + t.bonus;
          body = t.desc + ' —— ' + t.lore;
          badge = t.rarity;
        } else {
          var p = byId(DATA.pets, state.loadoutInspect.id);
          title = '【灵宠】' + p.name;
          sub = '速度 ' + p.speed + ' · 专属技「' + p.skill + '」 · 羁绊 ' + p.bonus;
          body = p.desc;
          badge = p.rarity;
        }
        insp.innerHTML = '<span class="rar-tag ' + rarityClass(badge) + '">' + badge + '</span>' +
          '<div class="insp-copy"><div class="insp-t">' + title + ' <span>' + sub + '</span></div><div class="insp-d">' + body + '</div></div>';
      }

      document.querySelectorAll('[data-inspect-type]').forEach(function (node) {
        node.addEventListener('click', function () {
          state.loadoutInspect = { type: node.dataset.inspectType, id: node.dataset.inspectId };
          renderLoadout();
        });
      });
    }

    // --- 页面 3: 战斗玩法 (阶段一: 选功法/灵宠/精怪出战 + 阶段二: 战斗内演武) ---
    function setBattleSubMode(mode) {
      state.battleMode = mode;
      var prep = document.getElementById('battlePrepStage');
      var combat = document.getElementById('battleCombatStage');
      if (prep) prep.style.display = mode === 'prep' ? 'block' : 'none';
      if (combat) combat.style.display = mode === 'combat' ? 'block' : 'none';
      document.querySelectorAll('.bmode-btn').forEach(function (b) {
        b.classList.toggle('active', b.dataset.bmode === mode);
      });
      if (mode === 'combat') {
        syncCombatLineupVisuals();
      } else {
        stopBattleTimer();
        renderPrep();
      }
    }

    document.querySelectorAll('.bmode-btn').forEach(function (b) {
      b.addEventListener('click', function () { setBattleSubMode(b.dataset.bmode); });
    });

    function renderPrep() {
      var pwrEl = document.getElementById('prepAllyPower');
      if (pwrEl) pwrEl.textContent = computeLineupPower().toLocaleString('en-US');

      var pet = byId(DATA.pets, state.selectedPetId);
      var t0 = byId(DATA.techniques, state.selectedTechIds[0]);
      var t1 = byId(DATA.techniques, state.selectedTechIds[1]);
      var o0 = byId(DATA.occultisms, state.selectedOccIds[0]);
      var o1 = byId(DATA.occultisms, state.selectedOccIds[1]);

      // 实时刷新论剑对弈图中的我方灵宠/精怪预览
      var ppPet = document.getElementById('prepPreviewPetImg');
      var ppOcc = document.getElementById('prepPreviewOccImg');
      var ppNm = document.getElementById('prepPreviewPetName');
      if (ppPet) ppPet.src = pet.full;
      if (ppOcc) ppOcc.src = o0.full;
      if (ppNm) ppNm.textContent = '无名剑修 · ' + pet.name;

      var activeHost = document.getElementById('prepActiveSlots');
      if (activeHost) {
        activeHost.innerHTML =
          '<div class="slot-card ' + rarityClass(pet.rarity) + (state.prepTab === 'pets' ? ' focus-slot' : '') + '" data-jump-tab="pets">' +
            '<span class="slot-role">主战灵宠</span>' +
            '<img src="' + pet.icon + '" alt="">' +
            '<div class="slot-nm">' + pet.name + '</div><div class="slot-sub">速 ' + pet.speed + ' · ' + pet.skill + '</div>' +
          '</div>' +
          '<div class="slot-card ' + rarityClass(t0.rarity) + (state.prepTab === 'techniques' ? ' focus-slot' : '') + '" data-jump-tab="techniques">' +
            '<span class="slot-role">出战功法 · 壹</span>' +
            '<div class="slot-svg">' + ICONS[t0.iconKey] + '</div>' +
            '<div class="slot-nm">' + t0.name + '</div><div class="slot-sub">' + t0.tag + '</div>' +
          '</div>' +
          '<div class="slot-card ' + rarityClass(t1.rarity) + (state.prepTab === 'techniques' ? ' focus-slot' : '') + '" data-jump-tab="techniques">' +
            '<span class="slot-role">出战功法 · 贰</span>' +
            '<div class="slot-svg">' + ICONS[t1.iconKey] + '</div>' +
            '<div class="slot-nm">' + t1.name + '</div><div class="slot-sub">' + t1.tag + '</div>' +
          '</div>' +
          '<div class="slot-card ' + rarityClass(o0.rarity) + (state.prepTab === 'occultisms' ? ' focus-slot' : '') + '" data-jump-tab="occultisms">' +
            '<span class="slot-role">护道精怪 · 壹</span>' +
            '<img src="' + o0.icon + '" alt="">' +
            '<div class="slot-nm">' + o0.name + '</div><div class="slot-sub">' + o0.tag + '</div>' +
          '</div>' +
          '<div class="slot-card ' + rarityClass(o1.rarity) + (state.prepTab === 'occultisms' ? ' focus-slot' : '') + '" data-jump-tab="occultisms">' +
            '<span class="slot-role">护道精怪 · 贰</span>' +
            '<img src="' + o1.icon + '" alt="">' +
            '<div class="slot-nm">' + o1.name + '</div><div class="slot-sub">' + o1.tag + '</div>' +
          '</div>';

        activeHost.querySelectorAll('[data-jump-tab]').forEach(function (card) {
          card.addEventListener('click', function () {
            state.prepTab = card.dataset.jumpTab;
            renderPrep();
          });
        });
      }

      document.querySelectorAll('.prep-tab').forEach(function (t) {
        t.classList.toggle('active', t.dataset.preptab === state.prepTab);
      });

      var poolHost = document.getElementById('prepPoolGrid');
      if (poolHost) {
        var items = state.prepTab === 'pets' ? DATA.pets : (state.prepTab === 'techniques' ? DATA.techniques : DATA.occultisms);
        poolHost.innerHTML = items.filter(function (x) { return x.owned; }).map(function (it) {
          var isEquipped = (state.prepTab === 'pets' && state.selectedPetId === it.id) ||
                           (state.prepTab === 'techniques' && state.selectedTechIds.indexOf(it.id) >= 0) ||
                           (state.prepTab === 'occultisms' && state.selectedOccIds.indexOf(it.id) >= 0);
          var artHtml = state.prepTab === 'techniques'
            ? '<div class="pool-svg">' + ICONS[it.iconKey] + '</div>'
            : '<img class="pool-img" src="' + it.icon + '" alt="' + it.name + '">';
          return '<div class="pool-card ' + rarityClass(it.rarity) + (isEquipped ? ' equipped' : '') + '" data-pick-id="' + it.id + '">' +
            (isEquipped ? '<span class="eq-ribbon">出战中</span>' : '') +
            artHtml +
            '<div class="pool-body"><div class="pool-top"><b>' + it.name + '</b><span class="rar-tag ' + rarityClass(it.rarity) + '">' + it.rarity + '</span></div>' +
            '<div class="pool-sub">' + it.tag + (it.speed ? (' · 速 ' + it.speed) : (' · 战力 +' + it.power)) + '</div>' +
            '<div class="pool-desc">' + it.desc + '</div></div>' +
          '</div>';
        }).join('');

        poolHost.querySelectorAll('[data-pick-id]').forEach(function (card) {
          card.addEventListener('click', function () {
            var id = card.dataset.pickId;
            if (state.prepTab === 'pets') {
              state.selectedPetId = id;
            } else if (state.prepTab === 'techniques') {
              if (state.selectedTechIds.indexOf(id) < 0) {
                state.selectedTechIds = [state.selectedTechIds[1], id];
              }
            } else {
              if (state.selectedOccIds.indexOf(id) < 0) {
                state.selectedOccIds = [state.selectedOccIds[1], id];
              }
            }
            renderPrep();
          });
        });
      }
    }

    document.querySelectorAll('.prep-tab').forEach(function (t) {
      t.addEventListener('click', function () {
        state.prepTab = t.dataset.preptab;
        renderPrep();
      });
    });

    var btnEnterCombat = document.getElementById('btnEnterCombat');
    if (btnEnterCombat) {
      btnEnterCombat.addEventListener('click', function () {
        setBattleSubMode('combat');
        startCombat();
      });
    }

    // --- 战斗内实时演武 (同步所选灵宠 / 功法 / 精怪) ---
    var bState = { allyHp: 12000, foeHp: 11200, round: 1, step: 0, paused: false, spIdx: 0, speeds: [1, 2, 4], timer: null, logs: [] };

    function stopBattleTimer() {
      if (bState.timer) { clearInterval(bState.timer); bState.timer = null; }
    }

    function syncCombatLineupVisuals() {
      var pet = byId(DATA.pets, state.selectedPetId);
      var occ = byId(DATA.occultisms, state.selectedOccIds[0]);
      var t0 = byId(DATA.techniques, state.selectedTechIds[0]);
      var petHudImg = document.getElementById('combatPetHudImg');
      var petHudName = document.getElementById('combatPetHudName');
      var petStageImg = document.getElementById('combatStagePet');
      var occStageImg = document.getElementById('combatStageOcc');
      var qPetImg = document.getElementById('qPetImg');
      var qPetName = document.getElementById('qPetName');
      var skillTag = document.getElementById('combatSkillBanner');
      if (petHudImg) petHudImg.src = pet.icon;
      if (petHudName) petHudName.textContent = pet.name;
      if (petStageImg) petStageImg.src = pet.full;
      if (occStageImg) occStageImg.src = occ.full;
      if (qPetImg) qPetImg.src = pet.icon;
      if (qPetName) qPetName.textContent = pet.name;
      if (skillTag && !bState.timer) skillTag.textContent = '【 ' + t0.name + ' 】';
    }

    function renderCombatLogs() {
      var box = document.getElementById('combatLogLines');
      if (box) {
        box.innerHTML = bState.logs.slice(-8).map(function (l) { return '<div class="log-row">' + l + '</div>'; }).join('');
      }
    }

    function stepCombat() {
      if (bState.paused) return;
      var pet = byId(DATA.pets, state.selectedPetId);
      var t0 = byId(DATA.techniques, state.selectedTechIds[0]);
      var t1 = byId(DATA.techniques, state.selectedTechIds[1]);
      var chosenTech = (bState.round % 2 === 1) ? t0 : t1;
      var actors = [
        { qid: 'q0', name: '无名剑修', skill: chosenTech.name, foe: false, dmg: chosenTech.dmg },
        { qid: 'q1', name: pet.name, skill: pet.skill, foe: false, dmg: pet.dmg },
        { qid: 'q2', name: DATA.boss.name, skill: '五色神光大阵', foe: true, dmg: 1680 },
        { qid: 'q3', name: DATA.boss.petName, skill: '九幽紫电踏', foe: true, dmg: 960 }
      ];
      var idx = bState.step % 4;
      var act = actors[idx];
      bState.step++;
      if (bState.step % 4 === 1 && bState.step > 1) bState.round++;

      document.querySelectorAll('.q-actor').forEach(function (q) { q.classList.remove('active-turn'); });
      var activeQ = document.getElementById(act.qid);
      if (activeQ) activeQ.classList.add('active-turn');

      if (cfg.updateQueueLayout) {
        cfg.updateQueueLayout(idx, bState.step);
      }

      var rEl = document.getElementById('combatRoundNum');
      if (rEl) rEl.textContent = String(bState.round).padStart(2, '0');
      var skEl = document.getElementById('combatSkillBanner');
      if (skEl) {
        skEl.textContent = '【 ' + act.skill + ' 】';
        skEl.classList.remove('flash');
        void skEl.offsetWidth;
        skEl.classList.add('flash');
      }

      var dmg = Math.floor(act.dmg * (0.9 + Math.random() * 0.24));
      var crit = Math.random() > 0.58;
      if (crit) {
        dmg = Math.round(dmg * 1.35);
        var combatStage = document.getElementById('battleCombatStage');
        if (combatStage) {
          combatStage.classList.remove('shake');
          void combatStage.offsetWidth;
          combatStage.classList.add('shake');
        }
      }

      var dmgEl = document.getElementById('combatDmgFloat');
      if (dmgEl) {
        dmgEl.textContent = '-' + dmg.toLocaleString('en-US') + (crit ? ' 暴击!' : '');
        dmgEl.classList.remove('foe-hit', 'ally-hit', 'pop');
        void dmgEl.offsetWidth;
        dmgEl.classList.add(act.foe ? 'ally-hit' : 'foe-hit', 'pop');
      }

      // 剑气斩击 VFX 动画
      var vfx = document.getElementById('combatSlashVfx');
      if (vfx) {
        vfx.innerHTML = ICONS.slashVfx;
        vfx.classList.remove('on-foe', 'on-ally', 'play');
        void vfx.offsetWidth;
        vfx.classList.add(act.foe ? 'on-ally' : 'on-foe', 'play');
      }

      var heroEl = document.getElementById('combatStageHero');
      var bossEl = document.getElementById('combatStageBoss');
      if (heroEl && bossEl) {
        heroEl.classList.remove('lunge', 'hit');
        bossEl.classList.remove('lunge-foe', 'hit-foe');
        void heroEl.offsetWidth;
        if (act.foe) {
          bossEl.classList.add('lunge-foe');
          heroEl.classList.add('hit');
        } else {
          heroEl.classList.add('lunge');
          bossEl.classList.add('hit-foe');
        }
      }

      if (act.foe) {
        bState.allyHp = Math.max(0, bState.allyHp - dmg);
        var ap = Math.round((bState.allyHp / 12000) * 100);
        var ab = document.getElementById('combatAllyBar');
        var atr = document.getElementById('combatAllyTrail');
        var at = document.getElementById('combatAllyHp');
        if (ab) ab.style.width = ap + '%';
        if (atr) atr.style.width = ap + '%';
        if (at) at.textContent = bState.allyHp.toLocaleString('en-US') + ' / 12,000';
      } else {
        bState.foeHp = Math.max(0, bState.foeHp - dmg);
        var fp = Math.round((bState.foeHp / DATA.boss.maxHp) * 100);
        var fb = document.getElementById('combatFoeBar');
        var ftr = document.getElementById('combatFoeTrail');
        var ft = document.getElementById('combatFoeHp');
        if (fb) fb.style.width = fp + '%';
        if (ftr) ftr.style.width = fp + '%';
        if (ft) ft.textContent = bState.foeHp.toLocaleString('en-US') + ' / ' + DATA.boss.maxHp.toLocaleString('en-US');
      }

      bState.logs.push('第' + String(bState.round).padStart(2, '0') + '回 [' + act.name + '] 施展「' + act.skill + '」 伤害 ' + dmg + (crit ? ' (暴击)' : ''));
      renderCombatLogs();

      if (bState.foeHp <= 0 || bState.allyHp <= 0 || bState.round >= 30) {
        stopBattleTimer();
        var win = bState.foeHp <= 0;
        var st = document.getElementById('combatStateTxt');
        if (st) st.textContent = win ? '斩妖大捷' : '演武终局';
        var mt = document.getElementById('resultTitle');
        var ms = document.getElementById('resultSub');
        var mb = document.getElementById('resultModal');
        if (mt) mt.textContent = win ? '斩妖除魔 · 大获全胜' : '收剑暂歇 · 调整阵法';
        if (ms) ms.textContent = '于第 ' + String(bState.round).padStart(2, '0') + ' / 30 回合破敌 · 获灵石 ×680 · 妖丹 ×4';
        if (mb) mb.style.display = 'flex';
      }
    }

    function startCombat() {
      stopBattleTimer();
      syncCombatLineupVisuals();
      bState.allyHp = 12000;
      bState.foeHp = DATA.boss.maxHp;
      bState.round = 1;
      bState.step = 0;
      bState.paused = false;
      bState.logs = ['—— 行动队列按速度排序入列, 演武开始 ——'];
      renderCombatLogs();
      var ab = document.getElementById('combatAllyBar'); if (ab) ab.style.width = '100%';
      var atr = document.getElementById('combatAllyTrail'); if (atr) atr.style.width = '100%';
      var fb = document.getElementById('combatFoeBar'); if (fb) fb.style.width = '100%';
      var ftr = document.getElementById('combatFoeTrail'); if (ftr) ftr.style.width = '100%';
      var at = document.getElementById('combatAllyHp'); if (at) at.textContent = '12,000 / 12,000';
      var ft = document.getElementById('combatFoeHp'); if (ft) ft.textContent = DATA.boss.maxHp.toLocaleString('en-US') + ' / ' + DATA.boss.maxHp.toLocaleString('en-US');
      var st = document.getElementById('combatStateTxt'); if (st) st.textContent = '激战中';
      var pb = document.getElementById('btnCombatPause'); if (pb) pb.textContent = '暂停';
      var mb = document.getElementById('resultModal'); if (mb) mb.style.display = 'none';
      bState.timer = setInterval(stepCombat, Math.round(1220 / bState.speeds[bState.spIdx]));
    }

    var bStart = document.getElementById('btnCombatStart'); if (bStart) bStart.addEventListener('click', startCombat);
    var bRematch = document.getElementById('btnResultRematch'); if (bRematch) bRematch.addEventListener('click', startCombat);
    var bClose = document.getElementById('btnResultClose'); if (bClose) bClose.addEventListener('click', function () {
      var mb = document.getElementById('resultModal'); if (mb) mb.style.display = 'none';
    });
    var bBackPrep = document.getElementById('btnBackToPrep'); if (bBackPrep) bBackPrep.addEventListener('click', function () {
      setBattleSubMode('prep');
    });
    var bPause = document.getElementById('btnCombatPause'); if (bPause) bPause.addEventListener('click', function () {
      bState.paused = !bState.paused;
      bPause.textContent = bState.paused ? '继续' : '暂停';
      var st = document.getElementById('combatStateTxt'); if (st) st.textContent = bState.paused ? '已暂停' : '激战中';
    });
    var bSpeed = document.getElementById('btnCombatSpeed'); if (bSpeed) bSpeed.addEventListener('click', function () {
      bState.spIdx = (bState.spIdx + 1) % bState.speeds.length;
      bSpeed.textContent = '倍速 ×' + bState.speeds[bState.spIdx];
      if (bState.timer) {
        stopBattleTimer();
        bState.timer = setInterval(stepCombat, Math.round(1220 / bState.speeds[bState.spIdx]));
      }
    });
    var bAbort = document.getElementById('btnCombatAbort'); if (bAbort) bAbort.addEventListener('click', function () {
      stopBattleTimer();
      var mt = document.getElementById('resultTitle'); if (mt) mt.textContent = '主动收剑 · 退出交锋';
      var mb = document.getElementById('resultModal'); if (mb) mb.style.display = 'flex';
    });
    var bLogBtn = document.getElementById('btnCombatLog'); if (bLogBtn) bLogBtn.addEventListener('click', function () {
      var panel = document.getElementById('combatLogPanel');
      if (panel) panel.style.display = panel.style.display === 'none' ? 'block' : 'none';
    });

    // --- 页面 4: 山海图鉴 (灵宠 / 精怪 / 功法 + 破框立绘鉴赏台 + 未解锁水墨剪影古铜锁) ---
    function renderCodex() {
      document.querySelectorAll('.codex-tab').forEach(function (t) {
        t.classList.toggle('active', t.dataset.codextab === state.codexTab);
      });
      var list = state.codexTab === 'pets' ? DATA.pets : (state.codexTab === 'occultisms' ? DATA.occultisms : DATA.techniques);
      var found = false;
      for (var i = 0; i < list.length; i++) if (list[i].id === state.codexSelectedId) found = true;
      if (!found) state.codexSelectedId = list[0].id;

      var ownedCount = list.filter(function (x) { return x.owned; }).length;
      var progTxt = document.getElementById('codexProgTxt');
      var progBar = document.getElementById('codexProgBar');
      if (progTxt) progTxt.textContent = '本卷已收录 ' + ownedCount + ' / ' + list.length + ' · 图鉴羁绊: 攻击 +12% · 气血 +18%';
      if (progBar) progBar.style.width = Math.round((ownedCount / list.length) * 100) + '%';

      var grid = document.getElementById('codexGrid');
      if (grid) {
        grid.innerHTML = list.map(function (item) {
          var sel = item.id === state.codexSelectedId ? ' selected' : '';
          var lockCls = item.owned ? '' : ' locked';
          var visual = state.codexTab === 'techniques'
            ? '<div class="cdx-svg">' + ICONS[item.iconKey] + '</div>'
            : '<img class="cdx-img" src="' + item.icon + '" alt="' + item.name + '">';
          return '<div class="cdx-card ' + rarityClass(item.rarity) + sel + lockCls + '" data-cdx-id="' + item.id + '">' +
            '<span class="cdx-rar">' + item.rarity + '</span>' +
            '<div class="cdx-art-wrap">' + visual + (!item.owned ? '<div class="cdx-lock-ico">' + ICONS.bronzeLock + '</div>' : '') + '</div>' +
            '<div class="cdx-nameplate">' + item.name + '</div>' +
          '</div>';
        }).join('');

        grid.querySelectorAll('[data-cdx-id]').forEach(function (c) {
          c.addEventListener('click', function () {
            state.codexSelectedId = c.dataset.cdxId;
            renderCodex();
          });
        });
      }

      var cur = byId(list, state.codexSelectedId);
      var stage = document.getElementById('codexShowcase');
      if (stage) {
        var bigArt = state.codexTab === 'techniques'
          ? '<div class="cdx-big-svg' + (!cur.owned ? ' sil' : '') + '">' + ICONS[cur.iconKey] + '</div>'
          : '<img class="cdx-big-img' + (!cur.owned ? ' sil' : '') + '" src="' + cur.full + '" alt="' + cur.name + '">';
        stage.innerHTML =
          '<div class="cdx-stage-top">' +
            '<span class="rar-tag ' + rarityClass(cur.rarity) + '">' + cur.rarity + ' · ' + (cur.owned ? '已收录' : '尚未结缘') + '</span>' +
            '<span class="cdx-bonus">收录羁绊: ' + cur.bonus + '</span>' +
          '</div>' +
          '<div class="cdx-hero-frame">' +
            bigArt +
            '<button class="cdx-eye-btn" id="btnCodexFullArt" title="切换清赏全身模式">清赏全身</button>' +
          '</div>' +
          '<div class="cdx-info" id="codexInfoBlock">' +
            '<div class="cdx-title-row"><h3>' + cur.name + '</h3><span>' + cur.tag + '</span></div>' +
            '<p class="cdx-lore">「' + cur.lore + '」</p>' +
            '<div class="cdx-skill-box"><b>专属神通 · ' + (cur.skill || cur.name) + '</b><p>' + cur.desc + '</p></div>' +
          '</div>';
        var eyeBtn = document.getElementById('btnCodexFullArt');
        if (eyeBtn) {
          eyeBtn.addEventListener('click', function () {
            stage.classList.toggle('full-art-mode');
            eyeBtn.textContent = stage.classList.contains('full-art-mode') ? '复现题跋' : '清赏全身';
          });
        }
      }
    }

    document.querySelectorAll('.codex-tab').forEach(function (t) {
      t.addEventListener('click', function () {
        state.codexTab = t.dataset.codextab;
        renderCodex();
      });
    });

    // 注入左侧导航定制矢量图标
    var navIconMap = { home: ICONS.navHome, loadout: ICONS.navLoadout, battle: ICONS.navBattle, codex: ICONS.navCodex };
    document.querySelectorAll('[data-nav-icon]').forEach(function (slot) {
      slot.innerHTML = navIconMap[slot.dataset.navIcon] || '';
    });

    // 初始化默认视图
    var initView = params.get('view') || 'home';
    if (initView === 'battle-combat') {
      switchView('battle');
      setBattleSubMode('combat');
    } else {
      switchView(initView);
      if (initView === 'battle') setBattleSubMode('prep');
    }
    renderLoadout();
    renderPrep();
    renderCodex();
    syncCombatLineupVisuals();
  }

  global.CST_V2 = { ICONS: ICONS, DATA: DATA, boot: boot };
})(window);
