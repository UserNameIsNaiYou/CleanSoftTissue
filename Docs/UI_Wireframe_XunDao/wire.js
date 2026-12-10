/* ==========================================================================
   寻道挂机 MVP · UI 白模共用脚本
   职责：舞台等比缩放、屏幕切换、尺寸标注、栅格与安全区开关。
   无动效：只做一次性测量与定位，不做过渡与补间。
   ========================================================================== */

(function () {
  'use strict';

  var stage = document.getElementById('stage');
  var wrap = document.getElementById('stageWrap');
  var pagebar = document.querySelector('.pagebar');
  var hint = document.getElementById('pbHint');
  var buttons = Array.prototype.slice.call(document.querySelectorAll('[data-view-btn]'));

  function fit() {
    var barHeight = pagebar ? pagebar.offsetHeight : 0;
    var scale = Math.min(window.innerWidth / 1920, (window.innerHeight - barHeight) / 1080);
    wrap.style.transform = 'translate(-50%, -50%) scale(' + scale + ')';
  }

  function clearAnnotations() {
    var nodes = stage.querySelectorAll('.annot');
    for (var i = 0; i < nodes.length; i += 1) {
      nodes[i].parentNode.removeChild(nodes[i]);
    }
  }

  function paintAnnotations() {
    clearAnnotations();
    if (!document.body.classList.contains('show-annot')) { return; }

    var stageRect = stage.getBoundingClientRect();
    var scale = stageRect.width / 1920;
    if (!scale) { return; }

    var nodes = stage.querySelectorAll('[data-anno]');
    for (var i = 0; i < nodes.length; i += 1) {
      var node = nodes[i];
      if (node.offsetParent === null) { continue; }
      var rect = node.getBoundingClientRect();
      if (!rect.width || !rect.height) { continue; }

      var x = Math.round((rect.left - stageRect.left) / scale);
      var y = Math.round((rect.top - stageRect.top) / scale);
      var w = Math.round(rect.width / scale);
      var h = Math.round(rect.height / scale);

      var label = document.createElement('div');
      label.className = 'annot';
      label.textContent = node.getAttribute('data-anno') + '  ' + w + '×' + h + ' @ ' + x + ',' + y;
      label.style.left = x + 'px';
      label.style.top = (y > 21 ? y - 17 : y + 2) + 'px';
      stage.appendChild(label);
    }
  }

  function currentScreen() {
    return document.body.getAttribute('data-screen') || 'hud';
  }

  function applyScreen(name) {
    document.body.setAttribute('data-screen', name);
    var group = name.split('-')[0];
    for (var i = 0; i < buttons.length; i += 1) {
      var target = buttons[i].getAttribute('data-view-btn');
      var groupAttr = buttons[i].getAttribute('data-group');
      buttons[i].classList.toggle('is-on',
        target === name || (groupAttr !== null && groupAttr === group) || target === group);
    }
    if (hint) {
      for (var j = 0; j < buttons.length; j += 1) {
        if (buttons[j].getAttribute('data-view-btn') === name) {
          hint.textContent = buttons[j].getAttribute('data-hint') || '';
        }
      }
    }
    paintAnnotations();
  }

  function nextScreen(step) {
    var names = buttons.map(function (button) { return button.getAttribute('data-view-btn'); });
    var index = names.indexOf(currentScreen());
    if (index < 0) { return; }
    var target = index + step;
    if (target < 0 || target >= names.length) { return; }
    applyScreen(names[target]);
  }

  function bindToggle(id, className, onChange) {
    var input = document.getElementById(id);
    if (!input) { return; }
    document.body.classList.toggle(className, input.checked);
    input.addEventListener('change', function () {
      document.body.classList.toggle(className, input.checked);
      if (onChange) { onChange(); }
    });
  }

  function boot() {
    fit();

    for (var i = 0; i < buttons.length; i += 1) {
      buttons[i].addEventListener('click', function () {
        applyScreen(this.getAttribute('data-view-btn'));
      });
    }

    bindToggle('tgAnnot', 'show-annot', paintAnnotations);
    bindToggle('tgGrid', 'show-grid');
    bindToggle('tgSafe', 'show-safe');

    document.addEventListener('keydown', function (event) {
      if (event.key === 'ArrowRight') { nextScreen(1); }
      if (event.key === 'ArrowLeft') { nextScreen(-1); }
    });

    window.addEventListener('hashchange', function () {
      applyScreen(location.hash.replace('#', '') || 'hud');
    });

    window.addEventListener('resize', function () {
      fit();
      paintAnnotations();
    });

    var wanted = location.hash.replace('#', '');
    applyScreen(wanted || currentScreen());
  }

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', boot);
  } else {
    boot();
  }
}());
