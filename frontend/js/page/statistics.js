// statistics.js — расчёт и отрисовка статистики (SVG-графики).
window.TM = window.TM || {};

TM.statistics = (function () {
  function compute(tasks) {
    const total = tasks.length;
    const done = tasks.filter(function (t) { return t.status; }).length;
    const pending = total - done;
    const now = new Date();
    const today = now.getFullYear() + '-' + String(now.getMonth() + 1).padStart(2, '0') + '-' + String(now.getDate()).padStart(2, '0');
    const overdue = tasks.filter(function (t) { return !t.status && t.deadline && t.deadline < today; }).length;
    const byPriority = { 1: 0, 2: 0, 3: 0, 4: 0, 5: 0 };
    tasks.forEach(function (t) { byPriority[t.priority] = (byPriority[t.priority] || 0) + 1; });
    return { total: total, done: done, pending: pending, overdue: overdue, byPriority: byPriority, pct: total ? Math.round(done / total * 100) : 0 };
  }

  function donutSVG(done, total, pct) {
    const r = 48;
    const C = 2 * Math.PI * r;
    const dash = total ? (done / total) * C : 0;
    return '<svg class="donut" viewBox="0 0 120 120" role="img" aria-label="Выполнено ' + pct + ' процентов">' +
      '<circle class="donut-bg" cx="60" cy="60" r="' + r + '"/>' +
      (total ? '<circle class="donut-fg" cx="60" cy="60" r="' + r + '" stroke-dasharray="' + dash + ' ' + (C - dash) + '" transform="rotate(-90 60 60)"/>' : '') +
      '<text class="donut-text" x="60" y="60" text-anchor="middle" dominant-baseline="central">' + pct + '%</text>' +
    '</svg>';
  }

  function barsHTML(byPriority) {
    let max = 1;
    [1, 2, 3, 4, 5].forEach(function (p) { max = Math.max(max, byPriority[p] || 0); });
    return [1, 2, 3, 4, 5].map(function (p) {
      const count = byPriority[p] || 0;
      const width = count ? Math.round(count / max * 100) : 0;
      return '<li class="bar-row">' +
        '<span class="bar-label' + (p === 1 ? ' is-p1' : '') + '">P' + p + '</span>' +
        '<span class="bar-track"><span class="bar-fill" style="width:' + width + '%"></span></span>' +
        '<span class="bar-value">' + count + '</span>' +
      '</li>';
    }).join('');
  }

  function render(tasks, root) {
    const s = compute(tasks);
    root.innerHTML =
      '<article class="panel chart-card">' +
        '<h3 class="chart-title">Выполнение</h3>' +
        '<div class="donut-wrap">' + donutSVG(s.done, s.total, s.pct) +
          '<ul class="legend">' +
            '<li><span class="dot dot--ok"></span> Выполнено <span class="num">' + s.done + '</span></li>' +
            '<li><span class="dot dot--open"></span> В работе <span class="num">' + s.pending + '</span></li>' +
            '<li><span class="dot dot--late"></span> Просрочено <span class="num">' + s.overdue + '</span></li>' +
          '</ul>' +
        '</div>' +
      '</article>' +
      '<article class="panel chart-card">' +
        '<h3 class="chart-title">По приоритетам</h3>' +
        (s.total ? '<ol class="bars">' + barsHTML(s.byPriority) + '</ol>' : '<p class="chart-empty">Добавьте задачи — появится распределение.</p>') +
      '</article>' +
      '<article class="panel chart-card chart-card--wide">' +
        '<h3 class="chart-title">Сводка</h3>' +
        '<dl class="summary">' +
          '<div class="summary-row"><dt>Всего задач</dt><dd>' + s.total + '</dd></div>' +
          '<div class="summary-row"><dt>Выполнено</dt><dd>' + s.done + '</dd></div>' +
          '<div class="summary-row"><dt>В работе</dt><dd>' + s.pending + '</dd></div>' +
          '<div class="summary-row"><dt>Просрочено</dt><dd>' + s.overdue + '</dd></div>' +
          '<div class="summary-row"><dt>Завершено</dt><dd>' + s.pct + '%</dd></div>' +
        '</dl>' +
      '</article>';
  }

  return { compute: compute, render: render };
})();
