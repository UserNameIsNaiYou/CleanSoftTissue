// 对照台运行脚本：画布等比缩放 + 弹窗遮罩演示
(function () {
  var wrap = document.querySelector('.stage-wrap');
  var stage = document.getElementById('stage');

  function fit() {
    if (!wrap || !stage) return;
    var scale = Math.min(1, wrap.clientWidth / 1920);
    stage.style.transform = 'scale(' + scale + ')';
    wrap.style.height = (1080 * scale) + 'px';
  }

  function setModal(mode) {
    if (!stage) return;
    stage.classList.toggle('is-modal', mode === 'paper' || mode === 'legacy');
    stage.classList.toggle('is-legacy', mode === 'legacy');
  }

  document.querySelectorAll('[data-modal]').forEach(function (button) {
    button.addEventListener('click', function () {
      setModal(button.getAttribute('data-modal'));
    });
  });

  document.addEventListener('keydown', function (event) {
    if (event.key === 'Escape') setModal(null);
  });

  fit();
  window.addEventListener('resize', fit);
})();
