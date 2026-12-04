//v4-core.js：第二轮候选稿共用的数据、素材解析与交互
(function () {
	'use strict';

	var ART = '../../Game/Content/Art/';
	var X = '../../XDDQ/art/';

	var hero = {
		id: '140501', name: '无名剑修', atk: 2400, def: 860, hp: 12000, spd: 320, energy: 10000,
		frames: 'frames/players/140501/idle/'
	};

	//灵宠：取自 DT_Pet_Import.csv，q 为品质，every 为出手间隔回合
	var pets = [
		{ id: '111001', name: '灵狐', q: 1, atk: 60, def: 25, hp: 450, every: 3 },
		{ id: '111003', name: '山猿', q: 1, atk: 60, def: 25, hp: 450, every: 4 },
		{ id: '112002', name: '封豨', q: 2, atk: 120, def: 50, hp: 900, every: 4 },
		{ id: '112005', name: '蜂翁', q: 2, atk: 120, def: 50, hp: 900, every: 1 },
		{ id: '113001', name: '白泽', q: 3, atk: 180, def: 75, hp: 1350, every: 3 },
		{ id: '113006', name: '狌狌', q: 3, atk: 180, def: 75, hp: 1350, every: 3 },
		{ id: '114001', name: '应龙', q: 4, atk: 240, def: 100, hp: 1800, every: 5 },
		{ id: '114004', name: '九尾狐', q: 4, atk: 240, def: 100, hp: 1800, every: 2 },
		{ id: '115001', name: '青龙', q: 5, atk: 300, def: 125, hp: 2250, every: 1 },
		{ id: '115003', name: '朱雀', q: 5, atk: 300, def: 125, hp: 2250, every: 2 },
		{ id: '115009', name: '玄青螳', q: 5, atk: 300, def: 125, hp: 2250, every: 2 },
		{ id: '115010', name: '苍蝮龙', q: 5, atk: 300, def: 125, hp: 2250, every: 3 }
	];

	//招式：取自 DT_Trick_Import.csv 的十二门绝学，gate 为建议解锁阶数
	var tricks = [
		{ id: '10101', name: '斩仙剑诀', gate: 1, desc: '依已损气血动态放大伤害（150%~250%），命中附加 2 回合灼烧' },
		{ id: '10102', name: '青莲断岳剑诀', gate: 1, desc: '240% 直伤并击碎目标 25% 防御，持续 2 回合' },
		{ id: '10103', name: '九霄神雷诀', gate: 1, desc: '200% 直伤并使目标眩晕 1 次出手' },
		{ id: '10104', name: '离火焚天真诀', gate: 2, desc: '150% 直伤并种下 3 回合业火灼烧（每回合 45% 攻击）' },
		{ id: '10105', name: '太清御风心经', gate: 2, desc: '160% 直伤并提升自身 30% 速度，持续 2 回合' },
		{ id: '10106', name: '青莲净世障', gate: 2, desc: '凝聚 25% 最大生命护盾，恢复 15% 气血并提升 25% 防御' },
		{ id: '10107', name: '玄冰封魂印', gate: 3, desc: '180% 直伤并削弱敌方 30% 速度与 20% 攻击，持续 2 回合' },
		{ id: '10108', name: '血海噬魂斩', gate: 3, desc: '190% 直伤并汲取生机恢复自身 12% 最大生命' },
		{ id: '10109', name: '破军星陨击', gate: 3, desc: '180% 直伤；目标处于眩晕则额外追加 100% 倍率' },
		{ id: '10110', name: '万剑归宗诀', gate: 4, desc: '170% 直伤并提升自身 30% 暴击与 40% 爆伤，持续 2 回合' },
		{ id: '10111', name: '吞天噬灵诀', gate: 4, desc: '160% 直伤并抽取敌方 3000 能量化为己用' },
		{ id: '10112', name: '太虚混元道典', gate: 4, desc: '220% 直伤并全面提升自身 20% 攻防速，持续 2 回合' }
	];

	//秘术：取自 DT_Occultism_Import.csv，timing 为触发时机
	var occultisms = [
		{ id: '121001', name: '蘑菇精', q: 1, timing: '开战', desc: '开战时提升自身 6% 攻击与 3% 速度（常驻）' },
		{ id: '121002', name: '小卓子', q: 1, timing: '回合开始', desc: '每回合开始恢复 2% 最大生命并叠加 2% 暴击（最多 5 层）' },
		{ id: '121003', name: '兔子精', q: 1, timing: '出手前', desc: '出手前提升自身 6% 连击与暴击（持续 1 回合）' },
		{ id: '121004', name: '鸟精怪', q: 1, timing: '命中时', desc: '命中后附加 2 回合灼烧（每回合 15% 攻击）并削弱目标' },
		{ id: '121005', name: '刺藤精', q: 1, timing: '暴击时', desc: '暴击时恢复 3% 最大生命并回复 700 点能量' },
		{ id: '121006', name: '蝴蝶精', q: 1, timing: '闪避时', desc: '闪避成功后获得 4% 最大生命护盾并回复 1000 点能量' },
		{ id: '122001', name: '守饭童子', q: 2, timing: '受击后', desc: '受击后提升自身 8% 防御与抗暴（持续 2 回合）' },
		{ id: '122002', name: '巧手妹妹', q: 2, timing: '半血', desc: '气血首次低于 40% 时获得 18% 护盾并狂暴加攻 8%' },
		{ id: '122003', name: '虞美人', q: 2, timing: '开战', desc: '开战时提升自身 8% 攻击与 4% 速度（常驻）' },
		{ id: '122004', name: '香夫人', q: 2, timing: '回合开始', desc: '每回合开始恢复 4% 最大生命并叠加 4% 暴击（最多 5 层）' },
		{ id: '122005', name: '破阵书生', q: 2, timing: '出手前', desc: '出手前提升自身 8% 连击与暴击（持续 1 回合）' },
		{ id: '122006', name: '诗狂', q: 2, timing: '命中时', desc: '命中后附加 2 回合灼烧（每回合 30% 攻击）并削弱目标' },
		{ id: '122007', name: '金鱼大王', q: 2, timing: '暴击时', desc: '暴击时恢复 6% 最大生命并回复 900 点能量' },
		{ id: '122008', name: '山泽精', q: 2, timing: '闪避时', desc: '闪避成功后获得 8% 最大生命护盾并回复 1200 点能量' },
		{ id: '123001', name: '于瑶', q: 3, timing: '受击后', desc: '受击后提升自身 10% 防御与抗暴（持续 2 回合）' },
		{ id: '123002', name: '宝器阁主', q: 3, timing: '半血', desc: '气血首次低于 40% 时获得 22% 护盾并狂暴加攻 10%' },
		{ id: '123003', name: '女帝', q: 3, timing: '开战', desc: '开战时提升自身 10% 攻击与 5% 速度（常驻）' },
		{ id: '123004', name: '墨中仙', q: 3, timing: '回合开始', desc: '每回合开始恢复 6% 最大生命并叠加 6% 暴击（最多 5 层）' },
		{ id: '123005', name: '霸王', q: 3, timing: '出手前', desc: '出手前提升自身 10% 连击与暴击（持续 1 回合）' },
		{ id: '123006', name: '赛华佗', q: 3, timing: '命中时', desc: '命中后附加 2 回合灼烧（每回合 45% 攻击）并削弱目标' },
		{ id: '123007', name: '牛头', q: 3, timing: '暴击时', desc: '暴击时恢复 9% 最大生命并回复 1100 点能量' },
		{ id: '123008', name: '马面', q: 3, timing: '闪避时', desc: '闪避成功后获得 12% 最大生命护盾并回复 1400 点能量' },
		{ id: '123009', name: '山魈', q: 3, timing: '受击后', desc: '受击后提升自身 10% 防御与抗暴（持续 2 回合）' },
		{ id: '124001', name: '蟠桃仙人', q: 4, timing: '半血', desc: '气血首次低于 40% 时获得 26% 护盾并狂暴加攻 12%' },
		{ id: '124002', name: '大明王', q: 4, timing: '开战', desc: '开战时提升自身 12% 攻击与 6% 速度（常驻）' },
		{ id: '124003', name: '了道真', q: 4, timing: '回合开始', desc: '每回合开始恢复 8% 最大生命并叠加 8% 暴击（最多 5 层）' },
		{ id: '124004', name: '魔礼青', q: 4, timing: '出手前', desc: '出手前提升自身 12% 连击与暴击（持续 1 回合）' },
		{ id: '124005', name: '三眼真君', q: 4, timing: '命中时', desc: '命中后附加 2 回合灼烧（每回合 60% 攻击）并削弱目标' },
		{ id: '124006', name: '皇帝', q: 4, timing: '暴击时', desc: '暴击时恢复 12% 最大生命并回复 1300 点能量' },
		{ id: '124007', name: '大树妖', q: 4, timing: '闪避时', desc: '闪避成功后获得 16% 最大生命护盾并回复 1600 点能量' },
		{ id: '124008', name: '大山妖', q: 4, timing: '受击后', desc: '受击后提升自身 12% 防御与抗暴（持续 2 回合）' },
		{ id: '124009', name: '大鹏王', q: 4, timing: '半血', desc: '气血首次低于 40% 时获得 26% 护盾并狂暴加攻 12%' },
		{ id: '124010', name: '河伯', q: 4, timing: '开战', desc: '开战时提升自身 12% 攻击与 6% 速度（常驻）' },
		{ id: '124011', name: '混沌狼', q: 4, timing: '回合开始', desc: '每回合开始恢复 8% 最大生命并叠加 8% 暴击（最多 5 层）' },
		{ id: '125001', name: '梼杌', q: 5, timing: '出手前', desc: '出手前提升自身 14% 连击与暴击（持续 1 回合）' },
		{ id: '125002', name: '扶桑', q: 5, timing: '命中时', desc: '命中后附加 2 回合灼烧（每回合 75% 攻击）并削弱目标' },
		{ id: '125003', name: '小龙女', q: 5, timing: '暴击时', desc: '暴击时恢复 15% 最大生命并回复 1500 点能量' },
		{ id: '125004', name: '骨魅', q: 5, timing: '闪避时', desc: '闪避成功后获得 20% 最大生命护盾并回复 1800 点能量' },
		{ id: '125005', name: '玄冥蛟', q: 5, timing: '受击后', desc: '受击后提升自身 14% 防御与抗暴（持续 2 回合）' },
		{ id: '125006', name: '紫睛龙狮', q: 5, timing: '半血', desc: '气血首次低于 40% 时获得 30% 护盾并狂暴加攻 14%' },
		{ id: '125007', name: '刑天', q: 5, timing: '开战', desc: '开战时提升自身 14% 攻击与 7% 速度（常驻）' },
		{ id: '125008', name: '水官大帝', q: 5, timing: '回合开始', desc: '每回合开始恢复 10% 最大生命并叠加 10% 暴击（最多 5 层）' },
		{ id: '125009', name: '鬼将', q: 5, timing: '出手前', desc: '出手前提升自身 14% 连击与暴击（持续 1 回合）' },
		{ id: '125010', name: '雷公', q: 5, timing: '命中时', desc: '命中后附加 2 回合灼烧（每回合 75% 攻击）并削弱目标' },
		{ id: '125011', name: '黑麒麟', q: 5, timing: '暴击时', desc: '暴击时恢复 15% 最大生命并回复 1500 点能量' },
		{ id: '125012', name: '巨灵官', q: 5, timing: '闪避时', desc: '闪避成功后获得 20% 最大生命护盾并回复 1800 点能量' },
		{ id: '125015', name: '姜子牙', q: 5, timing: '受击后', desc: '受击后提升自身 14% 防御与抗暴（持续 2 回合）' },
		{ id: '125016', name: '申公豹', q: 5, timing: '半血', desc: '气血首次低于 40% 时获得 30% 护盾并狂暴加攻 14%' },
		{ id: '125017', name: '太乙真人', q: 5, timing: '开战', desc: '开战时提升自身 14% 攻击与 7% 速度（常驻）' },
		{ id: '125025', name: '镜花', q: 5, timing: '回合开始', desc: '每回合开始恢复 10% 最大生命并叠加 10% 暴击（最多 5 层）' },
		{ id: '125026', name: '狩魂', q: 5, timing: '出手前', desc: '出手前提升自身 14% 连击与暴击（持续 1 回合）' }
	];

	//丹药：项目尚无对应配置表，名称为本项目设计占位，图标取自 XDDQ 丹药图标
	var pillKinds = [
		{ key: 'atk', name: '攻元丹', stat: 'atk', label: '攻击', icon: '890001' },
		{ key: 'def', name: '御元丹', stat: 'def', label: '防御', icon: '890010' },
		{ key: 'hp', name: '血元丹', stat: 'hp', label: '气血', icon: '890050' },
		{ key: 'spd', name: '疾元丹', stat: 'spd', label: '速度', icon: '890100' }
	];

	var modes = [
		{ key: 'solo', name: '单机论剑', goal: '10 胜通关', hearts: 5, rival: 'AI 对手', timer: '无计时' },
		{ key: 'match', name: '随机匹配', goal: '10 胜通关', hearts: 5, rival: '同胜场真人（服务端结算）', timer: '有计时' },
		{ key: 'duo', name: '双人对战', goal: '1v1 先掉完心者负', hearts: 6, rival: '房间码好友', timer: '有计时' }
	];

	var S = {
		mode: 'solo', turn: 1, tier: 1, gold: 10, freeRoll: 1, hearts: 5, wins: 0, target: 10,
		pet: { id: '111001', lv: 1 }, trick: { id: '10101', lv: 1 },
		occ: ['121001', '122005'],
		stats: { atk: hero.atk, def: hero.def, hp: hero.hp, spd: hero.spd },
		shop: [], frozen: [false, false, false, false, false],
		seed: 20261204, rival: { name: '青崖散人', pet: '112002', wins: 0 }
	};

	var listeners = [];
	function emit() { for (var i = 0; i < listeners.length; i++) { listeners[i](); } }

	function rnd() {
		S.seed = (S.seed * 1103515245 + 12345) % 2147483648;
		return S.seed / 2147483648;
	}
	function pick(list) { return list[Math.floor(rnd() * list.length)]; }
	function find(list, id) {
		for (var i = 0; i < list.length; i++) { if (list[i].id === id) { return list[i]; } }
		return null;
	}
	function modeByKey(key) {
		for (var i = 0; i < modes.length; i++) { if (modes[i].key === key) { return modes[i]; } }
		return modes[0];
	}
	function petById(id) { return find(pets, id); }
	function trickById(id) { return find(tricks, id); }
	function occById(id) { return find(occultisms, id); }
	function tierOf(turn) { return Math.min(5, 1 + Math.floor((turn - 1) / 2)); }

	//素材解析：优先 XDDQ 游戏部件，缺图回退到项目已入库素材
	var missing = {};
	function probe(path) {
		if (missing[path] !== undefined) { return !missing[path]; }
		return true;
	}
	function art(path) { return ART + path; }
	function xddq(path) { return X + path; }

	function petAvatar(id) { return xddq('02_pet/circular_icon/' + id + '.png'); }
	function petIcon(id) { return xddq('02_pet/icon/' + id + '.png'); }
	function petArt(id, frame) { return art('frames/pets/' + id + '/stand/' + (frame || '0000') + '.png'); }
	function occAvatar(id) { return xddq('03_spirit/circular_icon/' + id + '.png'); }
	function occCard(id) { return xddq('03_spirit/spirit_card/' + id + '.png'); }
	function occRhombus(id) { return xddq('03_spirit/rhombus_icon/' + id + '.png'); }
	function occIcon(id) { return art('icons/occultisms/' + id + '.png'); }
	function pillIcon(icon) { return xddq('08_item_icon/' + icon + '.png'); }
	function heroAvatar() { return xddq('01_player/circular_icon/140501.png'); }
	function heroArt(frame) { return art(hero.frames + (frame || '0000') + '.png'); }
	//招式图标：取自 XDDQ 神通图标，无烤字，可安全复用
	var trickIcons = ['1100', '1101', '1102', '1200', '1201', '1202', '1203', '1300', '1301', '1302', '1303', '1304'];
	function trickIcon(i) { return xddq('04_universe/icon/' + trickIcons[i % trickIcons.length] + '.png'); }
	function cardBack(i) { return xddq('03_spirit/draw_card_result/LightOff/puzzle_getbg_0' + ((i % 6) + 1) + '.png'); }
	function stageBg(q) { return xddq('02_pet/lihui/typeBg/' + (q || 5) + '_full.jpg'); }
	function hallBg() { return xddq('02_pet/kernel_draw_bg/bg.png'); }
	function skyBg(n) { return xddq('07_prop/magic_treasure_pool_bg/' + (n || 2) + '.jpg'); }

	function iconOf(it) {
		if (it.kind === 'pet') { return petIcon(it.id); }
		if (it.kind === 'occ') { return occAvatar(it.id); }
		if (it.kind === 'pill') { return pillIcon(it.ref.icon); }
		return '';
	}

	function makeItem() {
		var r = rnd();
		var t = S.tier;
		if (r < 0.30) {
			var p = pick(pets.filter(function (x) { return x.q <= t; }));
			return { kind: 'pet', id: p.id, name: p.name, q: p.q, price: 3, ref: p };
		}
		if (r < 0.45) {
			var k = pick(tricks.filter(function (x) { return x.gate <= t; }));
			return { kind: 'trick', id: k.id, name: k.name, q: k.gate, price: 3, ref: k };
		}
		if (r < 0.75) {
			var o = pick(occultisms.filter(function (x) { return x.q <= t; }));
			return { kind: 'occ', id: o.id, name: o.name, q: o.q, price: 3, ref: o };
		}
		var kind = pick(pillKinds);
		var base = { atk: 180, def: 90, hp: 900, spd: 16 }[kind.stat];
		return { kind: 'pill', id: kind.key, name: kind.name, q: t, price: 2, ref: kind, value: base * t };
	}

	function rollShop(keepFrozen) {
		for (var i = 0; i < 5; i++) {
			if (keepFrozen && S.frozen[i] && S.shop[i]) { continue; }
			S.shop[i] = makeItem();
			S.frozen[i] = false;
		}
	}

	function reset() {
		S.seed = 20261204;
		S.turn = 1; S.tier = 1; S.gold = 10; S.freeRoll = 1; S.hearts = 5; S.wins = 0;
		S.pet = { id: '111001', lv: 1 }; S.trick = { id: '10101', lv: 1 };
		S.occ = ['121001', '122005'];
		S.stats = { atk: hero.atk, def: hero.def, hp: hero.hp, spd: hero.spd };
		S.frozen = [false, false, false, false, false];
		rollShop(false);
		emit();
	}

	function buy(i) {
		var it = S.shop[i];
		if (!it || S.gold < it.price) { return false; }
		if (it.kind === 'pet') {
			if (S.pet.id === it.id) { S.pet.lv = Math.min(3, S.pet.lv + 1); }
			else { S.gold += S.pet.lv; S.pet = { id: it.id, lv: 1 }; }
		} else if (it.kind === 'trick') {
			if (S.trick.id === it.id) { S.trick.lv = Math.min(3, S.trick.lv + 1); }
			else { S.gold += S.trick.lv; S.trick = { id: it.id, lv: 1 }; }
		} else if (it.kind === 'occ') {
			if (S.occ.indexOf(it.id) >= 0) { return false; }
			S.occ.push(it.id);
		} else {
			S.stats[it.ref.stat] += it.value;
		}
		S.gold -= it.price;
		S.shop[i] = null;
		S.frozen[i] = false;
		emit();
		return true;
	}

	function roll() {
		if (S.freeRoll > 0) { S.freeRoll--; rollShop(true); emit(); return true; }
		if (S.gold < 1) { return false; }
		S.gold -= 1;
		rollShop(true);
		emit();
		return true;
	}

	function freeze(i) {
		if (!S.shop[i]) { return; }
		S.frozen[i] = !S.frozen[i];
		emit();
	}

	function dropOcc(id) {
		var at = S.occ.indexOf(id);
		if (at >= 0) { S.occ.splice(at, 1); emit(); }
	}

	function endTurn() {
		S.turn++;
		S.tier = tierOf(S.turn);
		S.gold = 10;
		S.freeRoll = 1;
		rollShop(true);
		emit();
	}

	function setMode(key) { S.mode = key; S.hearts = key === 'duo' ? 6 : 5; emit(); }

	//战斗演示：固定脚本，只用于校验版面与信息层级，不接真实结算
	var script = [
		{ t: 'round', text: '第 1 回合', side: '' },
		{ t: 'banner', text: '普攻', side: 'self' },
		{ t: 'hit', text: '-1750', side: 'foe' },
		{ t: 'log', text: '无名剑修 普攻命中 青崖散人，造成 1750 伤害' },
		{ t: 'banner', text: '敌击', side: 'foe' },
		{ t: 'hit', text: '-1820', side: 'self' },
		{ t: 'log', text: '青崖散人 普攻命中 无名剑修，造成 1820 伤害' },
		{ t: 'banner', text: '协战', side: 'self' },
		{ t: 'hit', text: '-420', side: 'foe' },
		{ t: 'log', text: '灵狐 协同出手，造成 420 伤害' },
		{ t: 'round', text: '第 2 回合', side: '' },
		{ t: 'banner', text: '绝技', side: 'self' },
		{ t: 'hit', text: '-4320', side: 'foe', crit: true },
		{ t: 'log', text: '无名剑修 斩仙剑诀 暴击，造成 4320 伤害' },
		{ t: 'banner', text: '身陨', side: 'foe' },
		{ t: 'log', text: '青崖散人 气血归零' },
		{ t: 'end', text: '大捷', side: 'self' }
	];

	var B = { at: 0, playing: false, speed: 1, timer: null, hpSelf: 12000, hpFoe: 10500, energy: 0, round: 1 };

	function battleReset() {
		B.at = 0; B.playing = false; B.hpSelf = 12000; B.hpFoe = 10500; B.energy = 0; B.round = 1;
		if (B.timer) { clearInterval(B.timer); B.timer = null; }
		emit();
	}

	function battleStep() {
		if (B.at >= script.length) { battleStop(); return false; }
		var e = script[B.at++];
		if (e.t === 'hit') {
			var dmg = Math.abs(parseInt(e.text, 10)) || 0;
			if (e.side === 'foe') { B.hpFoe = Math.max(0, B.hpFoe - dmg); }
			else { B.hpSelf = Math.max(0, B.hpSelf - dmg); }
		}
		if (e.t === 'banner' && e.side === 'self') { B.energy = Math.min(10000, B.energy + 2000); }
		if (e.t === 'banner' && e.text === '绝技') { B.energy = 0; }
		if (e.t === 'round') { B.round = parseInt(e.text.replace(/\D/g, ''), 10) || B.round; }
		emit();
		return true;
	}

	function battlePlay() {
		if (B.playing) { return; }
		if (B.at >= script.length) { B.at = 0; B.hpSelf = 12000; B.hpFoe = 10500; B.energy = 0; B.round = 1; }
		B.playing = true;
		B.timer = setInterval(function () {
			if (!battleStep()) { battleStop(); }
		}, Math.round(900 / B.speed));
		emit();
	}

	function battleStop() {
		B.playing = false;
		if (B.timer) { clearInterval(B.timer); B.timer = null; }
		emit();
	}

	function battleSkip() {
		while (battleStep()) { /* 一次推到底 */ }
		battleStop();
	}

	function battleSpeed(x) { B.speed = x; if (B.playing) { battleStop(); battlePlay(); } else { emit(); } }

	//渲染
	function kindLabel(kind) {
		return { pet: '灵宠', trick: '招式', occ: '秘术', pill: '丹药' }[kind];
	}

	function pips(q) {
		var out = '';
		for (var i = 1; i <= 5; i++) { out += '<i class="v4-pip' + (i <= q ? ' is-on' : '') + '"></i>'; }
		return '<span class="v4-pips" aria-label="品质 ' + q + '">' + out + '</span>';
	}

	function itemDesc(it) {
		if (it.kind === 'pet') {
			return '攻 +' + it.ref.atk + '　防 +' + it.ref.def + '　血 +' + it.ref.hp + '　每 ' + it.ref.every + ' 回合协同出手';
		}
		if (it.kind === 'trick') { return it.ref.desc + '　满能量释放'; }
		if (it.kind === 'occ') { return it.ref.desc; }
		return it.ref.label + ' +' + it.value;
	}

	function itemHint(it) {
		if (it.kind === 'pet') {
			return S.pet.id === it.id ? '同名：买下即升阶' : '买下替换当前灵宠，返还 ' + S.pet.lv + ' 金';
		}
		if (it.kind === 'trick') {
			return S.trick.id === it.id ? '同名：买下即升阶' : '买下替换当前招式，返还 ' + S.trick.lv + ' 金';
		}
		if (it.kind === 'occ') {
			return S.occ.indexOf(it.id) >= 0 ? '已携带' : '买下加入秘术栏';
		}
		return '买下直接加到主角面板';
	}

	function slotMedia(it) {
		if (it.kind === 'trick') {
			return '<img class="v4-slot-art" src="' + trickIcon(tricks.indexOf(it.ref)) + '" alt="' + it.name + '">';
		}
		return '<img class="v4-slot-art" src="' + iconOf(it) + '" alt="' + it.name + '">';
	}

	function shopSlotHTML(it, i) {
		if (!it) {
			return '<div class="v4-slot is-empty" data-slot="' + i + '"><p class="v4-slot-empty">已售</p></div>';
		}
		var cls = 'v4-slot is-' + it.kind + (S.frozen[i] ? ' is-frozen' : '');
		return '<div class="' + cls + '" data-slot="' + i + '">' +
			'<div class="v4-slot-head"><span class="v4-kind">' + kindLabel(it.kind) + '</span>' + pips(it.q) + '</div>' +
			'<div class="v4-slot-media">' + slotMedia(it) + '</div>' +
			'<div class="v4-slot-body">' +
			'<p class="v4-slot-name">' + it.name + '</p>' +
			'<p class="v4-slot-desc">' + itemDesc(it) + '</p>' +
			'<p class="v4-slot-hint">' + itemHint(it) + '</p>' +
			'<div class="v4-slot-foot">' +
			'<span class="v4-price">' + it.price + ' 金</span>' +
			'<button type="button" class="v4-btn is-ghost" data-act="freeze" data-i="' + i + '">' + (S.frozen[i] ? '解冻' : '冻结') + '</button>' +
			'<button type="button" class="v4-btn is-primary" data-act="buy" data-i="' + i + '"' + (S.gold < it.price ? ' disabled' : '') + '>购买</button>' +
			'</div></div></div>';
	}

	function renderShop(el) {
		if (!el) { return; }
		var html = '';
		for (var i = 0; i < 5; i++) { html += shopSlotHTML(S.shop[i], i); }
		el.innerHTML = html;
	}

	function renderOcc(el) {
		if (!el) { return; }
		var html = '';
		for (var i = 0; i < S.occ.length; i++) {
			var o = occById(S.occ[i]);
			if (!o) { continue; }
			html += '<button type="button" class="v4-occ" data-act="dropocc" data-id="' + o.id + '" title="点击卸下">' +
				'<img src="' + occAvatar(o.id) + '" alt="' + o.name + '">' +
				'<span class="v4-occ-name">' + o.name + '</span>' +
				'<span class="v4-occ-timing">' + o.timing + '</span></button>';
		}
		el.innerHTML = html;
	}

	function renderPet(el) {
		if (!el) { return; }
		var p = petById(S.pet.id);
		el.innerHTML = '<div class="v4-unit is-pet">' +
			'<img class="v4-unit-art" src="' + petArt(p.id) + '" alt="' + p.name + '">' +
			'<div class="v4-unit-body">' +
			'<p class="v4-unit-name">' + p.name + '<span class="v4-lv">' + S.pet.lv + ' 阶</span></p>' +
			'<p class="v4-unit-line">攻 +' + p.atk + '　防 +' + p.def + '　血 +' + p.hp + '</p>' +
			'<p class="v4-unit-line">每 ' + p.every + ' 回合协同出手</p>' +
			'</div>' + pips(p.q) + '</div>';
	}

	function renderTrick(el) {
		if (!el) { return; }
		var k = trickById(S.trick.id);
		el.innerHTML = '<div class="v4-trick">' +
			'<img class="v4-trick-icon" src="' + trickIcon(tricks.indexOf(k)) + '" alt="' + k.name + '">' +
			'<div class="v4-trick-body"><p class="v4-trick-name">' + k.name + '<span class="v4-lv">' + S.trick.lv + ' 阶</span></p>' +
			'<p class="v4-trick-desc">' + k.desc + '</p></div></div>';
	}

	function renderStats(el) {
		if (!el) { return; }
		var rows = [['攻击', S.stats.atk], ['防御', S.stats.def], ['气血', S.stats.hp], ['速度', S.stats.spd]];
		var html = '';
		for (var i = 0; i < rows.length; i++) {
			html += '<div class="v4-stat"><span class="v4-stat-k">' + rows[i][0] + '</span>' +
				'<span class="v4-stat-v">' + rows[i][1] + '</span></div>';
		}
		el.innerHTML = html;
	}

	function renderTop(el) {
		if (!el) { return; }
		var m = modeByKey(S.mode);
		el.innerHTML =
			'<div class="v4-top-cell"><span class="v4-top-k">回合</span><span class="v4-top-v">' + S.turn + '</span></div>' +
			'<div class="v4-top-cell"><span class="v4-top-k">阶数</span><span class="v4-top-v">' + S.tier + '</span></div>' +
			'<div class="v4-top-cell"><span class="v4-top-k">金币</span><span class="v4-top-v">' + S.gold + '</span></div>' +
			'<div class="v4-top-cell"><span class="v4-top-k">心</span><span class="v4-top-v">' + S.hearts + '</span></div>' +
			'<div class="v4-top-cell"><span class="v4-top-k">胜场</span><span class="v4-top-v">' + S.wins + ' / ' + S.target + '</span></div>' +
			'<div class="v4-top-cell is-wide"><span class="v4-top-k">' + m.name + '</span><span class="v4-top-v">' + m.goal + '</span></div>';
	}

	function renderBattleLog(el) {
		if (!el) { return; }
		var html = '';
		for (var i = 0; i < B.at && i < script.length; i++) {
			if (script[i].t === 'log') { html += '<p class="v4-log-line">' + script[i].text + '</p>'; }
		}
		el.innerHTML = html || '<p class="v4-log-line is-dim">尚无战报</p>';
	}

	function renderBattleState(els) {
		var e = script[Math.max(0, B.at - 1)] || script[0];
		if (els.banner) {
			els.banner.textContent = e.t === 'banner' ? e.text : (e.t === 'round' ? e.text : '');
			els.banner.className = 'v4-banner' + (e.side ? ' is-' + e.side : '');
		}
		if (els.floatSelf) {
			els.floatSelf.textContent = (e.t === 'hit' && e.side === 'self') ? e.text : '';
			els.floatSelf.className = 'v4-float is-self' + (e.crit ? ' is-crit' : '');
		}
		if (els.floatFoe) {
			els.floatFoe.textContent = (e.t === 'hit' && e.side === 'foe') ? e.text : '';
			els.floatFoe.className = 'v4-float' + (e.crit ? ' is-crit' : '');
		}
		if (els.round) { els.round.textContent = '第 ' + B.round + ' 回合'; }
		if (els.hpSelf) { els.hpSelf.style.setProperty('--v4-hp', (B.hpSelf / 12000 * 100) + '%'); }
		if (els.hpFoe) { els.hpFoe.style.setProperty('--v4-hp', (B.hpFoe / 10500 * 100) + '%'); }
		if (els.hpSelfText) { els.hpSelfText.textContent = B.hpSelf + ' / 12000'; }
		if (els.hpFoeText) { els.hpFoeText.textContent = B.hpFoe + ' / 10500'; }
		if (els.energy) { els.energy.style.setProperty('--v4-en', (B.energy / 10000 * 100) + '%'); }
		if (els.energyText) { els.energyText.textContent = B.energy + ' / 10000'; }
		if (els.result) { els.result.hidden = B.at < script.length; }
	}

	function bindViews(root) {
		var views = root.querySelectorAll('[data-view]');
		var navs = root.querySelectorAll('[data-goto]');
		function show(name) {
			for (var i = 0; i < views.length; i++) {
				views[i].hidden = views[i].getAttribute('data-view') !== name;
			}
			for (var j = 0; j < navs.length; j++) {
				var on = navs[j].getAttribute('data-goto') === name;
				navs[j].classList.toggle('is-on', on);
				navs[j].setAttribute('aria-current', on ? 'page' : 'false');
			}
		}
		root.addEventListener('click', function (ev) {
			var t = ev.target.closest('[data-goto]');
			if (t) { show(t.getAttribute('data-goto')); }
		});
		show('home');
		return show;
	}

	function bindActs(root) {
		root.addEventListener('click', function (ev) {
			var t = ev.target.closest('[data-act]');
			if (!t) { return; }
			var act = t.getAttribute('data-act');
			var i = parseInt(t.getAttribute('data-i'), 10);
			if (act === 'buy') { buy(i); }
			else if (act === 'freeze') { freeze(i); }
			else if (act === 'roll') { roll(); }
			else if (act === 'endturn') { endTurn(); }
			else if (act === 'dropocc') { dropOcc(t.getAttribute('data-id')); }
			else if (act === 'reset') { reset(); }
			else if (act === 'mode') { setMode(t.getAttribute('data-key')); }
			else if (act === 'play') { battlePlay(); }
			else if (act === 'skip') { battleSkip(); }
			else if (act === 'speed') { battleSpeed(parseInt(t.getAttribute('data-x'), 10)); }
			else if (act === 'battlereset') { battleReset(); }
		});
	}

	function frameAnim(img, kind, id, count, ms) {
		if (!img) { return; }
		var n = 0;
		setInterval(function () {
			n = (n + 1) % count;
			var pad = ('000' + n).slice(-4);
			img.src = kind === 'hero' ? heroArt(pad) : petArt(id, pad);
		}, ms);
	}

	window.V4 = {
		ART: ART, X: X, hero: hero, pets: pets, tricks: tricks, occultisms: occultisms, modes: modes, pillKinds: pillKinds,
		state: S, battle: B, script: script,
		on: function (fn) { listeners.push(fn); },
		reset: reset, buy: buy, roll: roll, freeze: freeze, endTurn: endTurn, setMode: setMode,
		battlePlay: battlePlay, battleStop: battleStop, battleSkip: battleSkip, battleSpeed: battleSpeed, battleReset: battleReset,
		petById: petById, trickById: trickById, occById: occById, modeByKey: modeByKey, tierOf: tierOf,
		art: art, xddq: xddq,
		petAvatar: petAvatar, petIcon: petIcon, petArt: petArt,
		occAvatar: occAvatar, occCard: occCard, occRhombus: occRhombus, occIcon: occIcon,
		pillIcon: pillIcon, heroAvatar: heroAvatar, heroArt: heroArt,
		magicName: null, trickIcon: trickIcon, cardBack: cardBack,
		stageBg: stageBg, hallBg: hallBg, skyBg: skyBg,
		renderShop: renderShop, renderOcc: renderOcc, renderPet: renderPet, renderTrick: renderTrick,
		renderStats: renderStats, renderTop: renderTop, renderBattleLog: renderBattleLog,
		renderBattleState: renderBattleState, bindViews: bindViews, bindActs: bindActs, frameAnim: frameAnim,
		probe: probe
	};
}());
