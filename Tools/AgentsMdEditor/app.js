(function () {
  "use strict";

  const STORAGE_KEY = "cleanSoftTissueAgentsMdEditor.v2";
  const AUTO_SAVE_KEY = "cleanSoftTissueAgentsMdEditor.autoSave";
  const BLOCK_LABELS = {
    heading: "标题",
    paragraph: "段落",
    list: "列表",
    quote: "引用",
    code: "代码块",
    divider: "分隔线",
    table: "表格"
  };
  const BLOCK_TYPES = ["heading", "paragraph", "list", "quote", "code", "divider", "table"];

  let blockSequence = 0;
  let saveTimer = null;
  let projectSaveTimer = null;
  let sourceSyncTimer = null;
  let toastTimer = null;

  const elements = {
    connectionBadge: document.getElementById("connection-badge"),
    viewTabs: document.querySelector(".view-tabs"),
    editTab: document.getElementById("edit-tab"),
    previewTab: document.getElementById("preview-tab"),
    sourceTab: document.getElementById("source-tab"),
    autoSaveToggle: document.getElementById("auto-save-toggle"),
    saveButton: document.getElementById("save-button"),
    reloadButton: document.getElementById("reload-button"),
    importButton: document.getElementById("import-button"),
    copyMarkdownButton: document.getElementById("copy-markdown-button"),
    helpButton: document.getElementById("help-button"),
    helpCloseButton: document.getElementById("help-close-button"),
    helpPopover: document.getElementById("help-popover"),
    fileInput: document.getElementById("file-input"),
    outlineCount: document.getElementById("outline-count"),
    outlineList: document.getElementById("outline-list"),
    outlineEmpty: document.getElementById("outline-empty"),
    scrollViewport: document.querySelector(".scroll-viewport"),
    folioFilename: document.getElementById("folio-filename"),
    folioSubtitle: document.getElementById("folio-subtitle"),
    folioStats: document.getElementById("folio-stats"),
    editView: document.getElementById("edit-view"),
    previewView: document.getElementById("preview-view"),
    sourceView: document.getElementById("source-view"),
    blockStream: document.getElementById("block-stream"),
    footerInsertPalette: document.getElementById("footer-insert-palette"),
    markdownPreview: document.getElementById("markdown-preview"),
    markdownSource: document.getElementById("markdown-source"),
    saveStatus: document.getElementById("save-status"),
    documentStats: document.getElementById("document-stats"),
    toast: document.getElementById("toast")
  };

  const state = {
    documentName: "AGENTS.md",
    blocks: [],
    focusedBlockId: null,
    activeOutlineBlockId: null,
    openInsertIndex: null,
    view: "edit",
    projectConnected: false,
    projectRevision: null,
    projectModifiedAt: null,
    autoSave: true,
    dirty: false,
    saving: false
  };

  //为每个内容块生成唯一标识.
  function createBlockId() {
    blockSequence += 1;
    if (window.crypto && typeof window.crypto.randomUUID === "function") {
      return window.crypto.randomUUID();
    }
    return `block-${Date.now()}-${blockSequence}`;
  }

  //创建一个列表项结构,保留缩进空格数与有序标记.
  function createListItem(text = "", ordered = false, indentSpaces = 0) {
    return {
      text: String(text ?? ""),
      ordered: Boolean(ordered),
      indentSpaces: Math.max(0, Number(indentSpaces) || 0)
    };
  }

  //按类型创建默认内容块.
  function createBlock(type) {
    const block = {
      blockId: createBlockId(),
      type: type
    };

    if (type === "heading") {
      block.level = 2;
      block.text = "";
    } else if (type === "paragraph" || type === "quote") {
      block.text = "";
    } else if (type === "list") {
      block.items = [createListItem("", false, 0)];
    } else if (type === "code") {
      block.language = "";
      block.text = "";
    } else if (type === "table") {
      block.headers = ["", ""];
      block.rows = [
        ["", ""],
        ["", ""]
      ];
    }

    return block;
  }

  //按编号查找内容块.
  function getBlockById(blockId) {
    return state.blocks.find((block) => block.blockId === blockId) || null;
  }

  //限制标题级别在H1到H6之间.
  function clampHeadingLevel(value) {
    const level = Number(value);
    if (!Number.isFinite(level)) {
      return 2;
    }
    return Math.min(6, Math.max(1, Math.trunc(level)));
  }

  //规范化从本地草稿读取的单块数据,兼容旧版字符串列表.
  function normalizeLoadedBlock(rawBlock, usedBlockIds) {
    const type = Object.prototype.hasOwnProperty.call(BLOCK_LABELS, rawBlock.type) ? rawBlock.type : "paragraph";
    const block = createBlock(type);
    const storedBlockId = typeof rawBlock.blockId === "string" ? rawBlock.blockId : "";

    block.blockId = storedBlockId && !usedBlockIds.has(storedBlockId) ? storedBlockId : createBlockId();
    usedBlockIds.add(block.blockId);

    if (type === "heading") {
      block.level = clampHeadingLevel(rawBlock.level);
      block.text = String(rawBlock.text ?? "");
    } else if (type === "paragraph" || type === "quote") {
      block.text = String(rawBlock.text ?? "");
    } else if (type === "list") {
      const legacyOrdered = Boolean(rawBlock.ordered);
      if (Array.isArray(rawBlock.items) && rawBlock.items.length > 0) {
        block.items = rawBlock.items.map((item) => {
          if (item && typeof item === "object") {
            return createListItem(item.text ?? "", item.ordered ?? legacyOrdered, item.indentSpaces ?? 0);
          }
          return createListItem(String(item ?? ""), legacyOrdered, 0);
        });
      } else {
        block.items = [createListItem("", legacyOrdered, 0)];
      }
    } else if (type === "code") {
      block.language = String(rawBlock.language ?? "");
      block.text = String(rawBlock.text ?? "");
    } else if (type === "table") {
      const headers = Array.isArray(rawBlock.headers) ? rawBlock.headers.map((value) => String(value ?? "")) : [];
      const rows = Array.isArray(rawBlock.rows)
        ? rawBlock.rows.map((row) => (Array.isArray(row) ? row.map((value) => String(value ?? "")) : []))
        : [];
      const columnCount = Math.max(1, headers.length, ...rows.map((row) => row.length));

      block.headers = Array.from({ length: columnCount }, (_, index) => headers[index] ?? "");
      block.rows = rows.length > 0
        ? rows.map((row) => Array.from({ length: columnCount }, (_, index) => row[index] ?? ""))
        : [Array.from({ length: columnCount }, () => "")];
    }

    return block;
  }

  //从浏览器本地存储恢复草稿状态.
  function loadState() {
    try {
      const storedState = window.localStorage.getItem(STORAGE_KEY);
      if (!storedState) {
        return false;
      }
      const parsedState = JSON.parse(storedState);
      if (!parsedState || !Array.isArray(parsedState.blocks)) {
        return false;
      }
      const usedBlockIds = new Set();
      state.documentName = typeof parsedState.documentName === "string" && parsedState.documentName.trim()
        ? parsedState.documentName
        : "AGENTS.md";
      state.blocks = parsedState.blocks
        .filter((block) => block && typeof block === "object")
        .map((block) => normalizeLoadedBlock(block, usedBlockIds));
      state.focusedBlockId = state.blocks.some((block) => block.blockId === parsedState.selectedBlockId)
        ? parsedState.selectedBlockId
        : state.blocks[0]?.blockId ?? null;
      state.view = ["edit", "preview", "source"].includes(parsedState.view) ? parsedState.view : "edit";
      return true;
    } catch (error) {
      return false;
    }
  }

  //保存当前文档草稿到本地存储.
  function saveState(updateStatus = true) {
    try {
      window.localStorage.setItem(STORAGE_KEY, JSON.stringify({
        documentName: state.documentName,
        blocks: state.blocks,
        selectedBlockId: state.focusedBlockId,
        view: state.view
      }));
      if (updateStatus) {
        setSaveStatus(`已保存浏览器草稿 ${formatTime(new Date())}`, "saved");
      }
    } catch (error) {
      if (updateStatus) {
        setSaveStatus("浏览器草稿保存失败, 请及时导出文件", "error");
      }
    }
  }

  //在修改停顿后调度自动保存.
  function scheduleSave() {
    state.dirty = true;
    window.clearTimeout(saveTimer);
    window.clearTimeout(projectSaveTimer);

    if (state.projectConnected && state.autoSave) {
      setSaveStatus("等待自动保存到 AGENTS.md...", "saving");
      projectSaveTimer = window.setTimeout(saveToProject, 900);
      return;
    }

    if (state.projectConnected) {
      setSaveStatus("自动保存已关闭, 有未保存修改", "error");
      saveTimer = window.setTimeout(() => saveState(false), 350);
      return;
    }

    setSaveStatus("保存浏览器草稿...", "saving");
    saveTimer = window.setTimeout(() => saveState(true), 350);
  }

  //格式化状态栏时间.
  function formatTime(date) {
    return date.toLocaleTimeString("zh-CN", {
      hour: "2-digit",
      minute: "2-digit",
      second: "2-digit",
      hour12: false
    });
  }

  //更新底栏保存状态指示.
  function setSaveStatus(message, mode) {
    elements.saveStatus.textContent = message;
    elements.saveStatus.classList.toggle("is-saving", mode === "saving");
    elements.saveStatus.classList.toggle("is-saved", mode === "saved");
    elements.saveStatus.classList.toggle("is-error", mode === "error");
  }

  //显示右下角轻量提示.
  function showToast(message) {
    window.clearTimeout(toastTimer);
    elements.toast.textContent = message;
    elements.toast.classList.add("is-visible");
    toastTimer = window.setTimeout(() => {
      elements.toast.classList.remove("is-visible");
    }, 2200);
  }

  //发起JSON请求并携带错误码与响应体.
  async function requestJson(url, options = {}) {
    const response = await fetch(url, options);
    const payload = await response.json().catch(() => ({}));
    if (!response.ok) {
      const error = new Error(payload.message || `Request failed with status ${response.status}.`);
      error.status = response.status;
      error.payload = payload;
      throw error;
    }
    return payload;
  }

  //检查本地Python项目文件服务是否在线.
  async function checkProjectConnection() {
    const controller = new AbortController();
    const timeout = window.setTimeout(() => controller.abort(), 1500);
    try {
      const health = await requestJson("/api/health", { signal: controller.signal });
      return health.ok === true;
    } catch (error) {
      return false;
    } finally {
      window.clearTimeout(timeout);
    }
  }

  //读取自动保存开关偏好.
  function loadAutoSavePreference() {
    try {
      state.autoSave = window.localStorage.getItem(AUTO_SAVE_KEY) !== "false";
    } catch (error) {
      state.autoSave = true;
    }
    elements.autoSaveToggle.checked = state.autoSave;
  }

  //持久化自动保存开关偏好.
  function persistAutoSavePreference() {
    try {
      window.localStorage.setItem(AUTO_SAVE_KEY, String(state.autoSave));
    } catch (error) {
      return;
    }
  }

  //同步顶栏在线状态与按钮文案.
  function updateConnectionUI() {
    const connected = state.projectConnected;
    elements.connectionBadge.dataset.state = connected ? "online" : "offline";
    elements.connectionBadge.textContent = connected ? "项目直连" : "本地模式";
    elements.autoSaveToggle.disabled = !connected;
    elements.reloadButton.disabled = !connected;
    elements.saveButton.textContent = connected ? "保存到 AGENTS.md" : "导出 AGENTS.md";
  }

  //用服务端载入的文档刷新编辑器全部状态.
  function applyLoadedProjectDocument(payload) {
    state.blocks = parseMarkdown(payload.content || "");
    state.focusedBlockId = state.blocks[0]?.blockId ?? null;
    state.activeOutlineBlockId = state.blocks.find((block) => block.type === "heading" && block.level <= 3)?.blockId ?? null;
    state.documentName = "AGENTS.md";
    state.projectRevision = payload.revision;
    state.projectModifiedAt = payload.modifiedAt;
    state.dirty = false;
    renderAll();
  }

  //从本地服务读取项目AGENTS.md.
  async function loadProjectDocument(showMessage = true) {
    const payload = await requestJson("/api/document");
    applyLoadedProjectDocument(payload);
    setSaveStatus("已读取项目 AGENTS.md", "saved");
    if (showMessage) {
      showToast("已读取项目 AGENTS.md");
    }
  }

  //发送文档快照写回本地服务.
  async function putProjectDocument(revision, content) {
    return requestJson("/api/document", {
      method: "PUT",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        content: content,
        revision: revision
      })
    });
  }

  //将当前内容保存到仓库根AGENTS.md或离线导出.
  async function saveToProject() {
    if (state.view === "source") {
      syncBlocksFromSource(false);
    }

    if (!state.projectConnected) {
      await exportDocument();
      return;
    }
    if (state.saving) {
      return;
    }

    const contentToSave = serializeDocument();
    state.saving = true;
    setSaveStatus("正在保存到 AGENTS.md...", "saving");
    try {
      let payload;
      try {
        payload = await putProjectDocument(state.projectRevision, contentToSave);
      } catch (error) {
        if (error.status !== 409 || !error.payload?.current) {
          throw error;
        }
        const overwrite = window.confirm("项目 AGENTS.md 已被外部修改. 是否用当前页面覆盖?");
        if (!overwrite) {
          setSaveStatus("保存冲突, 当前页面未覆盖项目文件", "error");
          showToast("检测到项目文件被外部修改");
          return;
        }
        payload = await putProjectDocument(error.payload.current.revision, contentToSave);
      }

      state.projectRevision = payload.revision;
      state.projectModifiedAt = payload.modifiedAt;
      state.dirty = serializeDocument() !== contentToSave;
      setSaveStatus(`已保存 AGENTS.md ${formatTime(new Date())}`, "saved");
      showToast("已保存到项目 AGENTS.md");
      if (state.dirty && state.autoSave) {
        scheduleSave();
      }
    } catch (error) {
      setSaveStatus("保存失败, 请检查本地服务", "error");
      showToast("保存失败, 请检查本地服务");
    } finally {
      state.saving = false;
    }
  }

  //重新读取项目文件并提示未保存修改.
  async function reloadProjectDocument() {
    if (!state.projectConnected) {
      return;
    }
    if (state.dirty && !window.confirm("重新读取会丢弃当前未保存修改, 是否继续?")) {
      return;
    }
    try {
      await loadProjectDocument(true);
    } catch (error) {
      setSaveStatus("读取项目文件失败", "error");
      showToast("读取项目文件失败");
    }
  }

  //启动时优先连接项目服务,否则恢复浏览器草稿.
  async function initializeDocument() {
    state.projectConnected = await checkProjectConnection();
    updateConnectionUI();

    if (state.projectConnected) {
      try {
        await loadProjectDocument(false);
        return;
      } catch (error) {
        state.projectConnected = false;
        updateConnectionUI();
      }
    }

    const restored = loadState();
    setView(state.view, false);
    renderAll();
    setSaveStatus(restored ? "已从浏览器草稿恢复" : "浏览器本地模式", restored ? "saved" : "idle");
  }

  //转义HTML特殊字符.
  function escapeHtml(value) {
    return String(value ?? "")
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;")
      .replace(/'/g, "&#39;");
  }

  //过滤链接与图片地址协议.
  function sanitizeUrl(value) {
    const url = String(value ?? "").trim();
    if (/^(https?:\/\/|mailto:|\/|#|\.\/|\.\.\/)/i.test(url)) {
      return url;
    }
    if (!/^[a-z][a-z0-9+.-]*:/i.test(url)) {
      return url;
    }
    return "#";
  }

  //渲染安全行内Markdown语法.
  function renderInline(text) {
    const codeSpans = [];
    let rendered = escapeHtml(text);

    rendered = rendered.replace(/`([^`]+)`/g, (match, codeText) => {
      const token = `\u0000CODE${codeSpans.length}\u0000`;
      codeSpans.push(`<code>${codeText}</code>`);
      return token;
    });

    rendered = rendered.replace(/!\[([^\]]*)\]\(([^)\s]+)(?:\s+"[^"]*")?\)/g, (match, altText, url) => {
      return `<img src="${sanitizeUrl(url)}" alt="${altText}" loading="lazy">`;
    });

    rendered = rendered.replace(/\[([^\]]+)\]\(([^)\s]+)(?:\s+"[^"]*")?\)/g, (match, linkText, url) => {
      return `<a href="${sanitizeUrl(url)}">${linkText}</a>`;
    });

    rendered = rendered.replace(/\*\*([^*]+)\*\*/g, "<strong>$1</strong>");
    rendered = rendered.replace(/(^|[^\w])__([^_]+)__([^\w]|$)/g, "$1<strong>$2</strong>$3");
    rendered = rendered.replace(/~~([^~]+)~~/g, "<del>$1</del>");
    rendered = rendered.replace(/\*([^*]+)\*/g, "<em>$1</em>");
    rendered = rendered.replace(/(^|[^\w])_([^_]+)_([^\w]|$)/g, "$1<em>$2</em>$3");
    rendered = rendered.replace(/\n/g, "<br>");
    rendered = rendered.replace(/\u0000CODE(\d+)\u0000/g, (match, index) => codeSpans[Number(index)] || "");
    return rendered;
  }

  //递归构建多级嵌套列表预览HTML.
  function renderNestedListHtml(items, startIndex, currentIndent) {
    const firstItem = items[startIndex];
    if (!firstItem) {
      return { html: "", nextIndex: startIndex };
    }
    const listTag = firstItem.ordered ? "ol" : "ul";
    let html = `<${listTag}>`;
    let index = startIndex;

    while (index < items.length) {
      const item = items[index];
      if (item.indentSpaces < currentIndent) {
        break;
      }
      if (item.indentSpaces > currentIndent) {
        const nested = renderNestedListHtml(items, index, item.indentSpaces);
        html += nested.html;
        index = nested.nextIndex;
        continue;
      }
      if (item.ordered !== firstItem.ordered) {
        break;
      }

      const taskMatch = String(item.text).match(/^\[([ xX])\]\s+(.*)$/);
      const itemBody = taskMatch
        ? `<span class="task-item"><input type="checkbox" disabled${taskMatch[1].toLowerCase() === "x" ? " checked" : ""}> <span>${renderInline(taskMatch[2])}</span></span>`
        : renderInline(item.text);

      index += 1;
      let childrenHtml = "";
      while (index < items.length && items[index].indentSpaces > currentIndent) {
        const nested = renderNestedListHtml(items, index, items[index].indentSpaces);
        childrenHtml += nested.html;
        index = nested.nextIndex;
      }

      html += `<li>${itemBody}${childrenHtml}</li>`;
    }

    html += `</${listTag}>`;
    return { html: html, nextIndex: index };
  }

  //将单个内容块渲染为预览卷HTML.
  function renderPreviewBlock(block) {
    if (block.type === "heading") {
      return `<h${block.level} data-preview-block="${escapeHtml(block.blockId)}">${renderInline(block.text)}</h${block.level}>`;
    }

    if (block.type === "paragraph") {
      return `<p>${renderInline(block.text)}</p>`;
    }

    if (block.type === "list") {
      let html = "";
      let index = 0;
      while (index < block.items.length) {
        const rendered = renderNestedListHtml(block.items, index, block.items[index].indentSpaces);
        html += rendered.html;
        index = rendered.nextIndex;
      }
      return html;
    }

    if (block.type === "quote") {
      const paragraphs = block.text.split("\n").map((line) => `<p>${renderInline(line)}</p>`).join("");
      return `<blockquote>${paragraphs}</blockquote>`;
    }

    if (block.type === "code") {
      const languageClass = block.language.trim() ? ` class="language-${escapeHtml(block.language.trim())}"` : "";
      return `<pre><code${languageClass}>${escapeHtml(block.text)}</code></pre>`;
    }

    if (block.type === "divider") {
      return "<hr>";
    }

    if (block.type === "table") {
      const columnCount = Math.max(1, block.headers.length, ...block.rows.map((row) => row.length));
      const headers = Array.from({ length: columnCount }, (_, index) => block.headers[index] ?? "");
      const headerCells = headers.map((value) => `<th>${renderInline(value)}</th>`).join("");
      const bodyRows = block.rows.map((row) => {
        const cells = Array.from({ length: columnCount }, (_, index) => `<td>${renderInline(row[index] ?? "")}</td>`).join("");
        return `<tr>${cells}</tr>`;
      }).join("");
      return `<table><thead><tr>${headerCells}</tr></thead><tbody>${bodyRows}</tbody></table>`;
    }

    return "";
  }

  //渲染完整预览卷.
  function renderPreview() {
    if (state.blocks.length === 0) {
      elements.markdownPreview.innerHTML = `
        <div class="empty-state">
          <div class="empty-state-title">卷面暂无内容</div>
          <div class="empty-state-text">回到编辑卷添加内容块, 此处会自动排印为宣纸成卷.</div>
        </div>`;
      return;
    }

    elements.markdownPreview.innerHTML = state.blocks.map(renderPreviewBlock).join("\n");
  }

  //转义表格单元格中的竖线与换行.
  function escapeTableCell(value) {
    return String(value ?? "")
      .replace(/\\/g, "\\\\")
      .replace(/\|/g, "\\|")
      .replace(/\n/g, "<br>");
  }

  //序列化表格块为Markdown文本.
  function serializeTable(block) {
    const columnCount = Math.max(1, block.headers.length, ...block.rows.map((row) => row.length));
    const headers = Array.from({ length: columnCount }, (_, index) => escapeTableCell(block.headers[index] ?? ""));
    const separator = Array.from({ length: columnCount }, () => "---");
    const rows = block.rows.map((row) => {
      const cells = Array.from({ length: columnCount }, (_, index) => escapeTableCell(row[index] ?? ""));
      return `| ${cells.join(" | ")} |`;
    });

    return [
      `| ${headers.join(" | ")} |`,
      `| ${separator.join(" | ")} |`,
      ...rows
    ].join("\n");
  }

  //计算多级列表中每项的Markdown前缀与编号,保持父级计数不被子项打断.
  function computeListDisplayMarkers(items) {
    const counters = new Map();
    return items.map((item) => {
      const indent = Math.max(0, Number(item.indentSpaces) || 0);
      for (const existingIndent of Array.from(counters.keys())) {
        if (existingIndent > indent) {
          counters.delete(existingIndent);
        }
      }
      if (!item.ordered) {
        return "-";
      }
      const nextIndex = (counters.get(indent) || 0) + 1;
      counters.set(indent, nextIndex);
      return `${nextIndex}.`;
    });
  }

  //序列化单个内容块为Markdown.
  function serializeBlock(block) {
    if (block.type === "heading") {
      return `${"#".repeat(block.level)} ${block.text.trim()}`.trimEnd();
    }

    if (block.type === "paragraph") {
      return block.text.trim();
    }

    if (block.type === "list") {
      const markers = computeListDisplayMarkers(block.items);
      return block.items.map((item, index) => {
        const prefix = " ".repeat(Math.max(0, Number(item.indentSpaces) || 0));
        return `${prefix}${markers[index]} ${item.text}`;
      }).join("\n");
    }

    if (block.type === "quote") {
      return block.text.split("\n").map((line) => (line ? `> ${line}` : ">")).join("\n");
    }

    if (block.type === "code") {
      return `\`\`\`${block.language.trim()}\n${block.text}\n\`\`\``;
    }

    if (block.type === "divider") {
      return "---";
    }

    if (block.type === "table") {
      return serializeTable(block);
    }

    return "";
  }

  //序列化整篇文档为Markdown文本.
  function serializeDocument() {
    const markdown = state.blocks
      .map(serializeBlock)
      .filter((blockMarkdown) => blockMarkdown.length > 0)
      .join("\n\n");
    return markdown ? `${markdown}\n` : "";
  }

  //拆分表格单行单元格并保留转义竖线.
  function splitTableRow(line) {
    const trimmed = line.trim().replace(/^\|/, "").replace(/\|$/, "");
    const cells = [];
    let currentCell = "";
    let escaped = false;

    for (const character of trimmed) {
      if (escaped) {
        currentCell += character === "|" ? "|" : `\\${character}`;
        escaped = false;
      } else if (character === "\\") {
        escaped = true;
      } else if (character === "|") {
        cells.push(currentCell.trim());
        currentCell = "";
      } else {
        currentCell += character;
      }
    }

    if (escaped) {
      currentCell += "\\";
    }
    cells.push(currentCell.trim());
    return cells;
  }

  //判断一行是否为Markdown表格分隔行.
  function isTableSeparator(line) {
    if (!line || !line.includes("|")) {
      return false;
    }
    const cells = splitTableRow(line);
    return cells.length > 0 && cells.every((cell) => /^:?-{3,}:?$/.test(cell));
  }

  //匹配列表行,保留缩进空格数与有序/无序类型.
  function matchListLine(line) {
    const match = line.match(/^([ \t]*)(?:([-*+])|(\d+)[.)])\s+(.*)$/);
    if (!match) {
      return null;
    }
    const indentSpaces = match[1].replace(/\t/g, "  ").length;
    const ordered = Boolean(match[3]);
    return {
      indentSpaces: indentSpaces,
      ordered: ordered,
      text: match[4]
    };
  }

  //判断是否开启新的代码围栏.
  function isFence(line) {
    return /^\s*(`{3,}|~{3,})/.test(line);
  }

  //判断是否为标题行.
  function isHeading(line) {
    return /^\s{0,3}#{1,6}\s+/.test(line);
  }

  //判断是否为水平分隔线.
  function isDivider(line) {
    return /^\s{0,3}((\*\s*){3,}|(-\s*){3,}|(_\s*){3,})$/.test(line);
  }

  //判断是否为引用行.
  function isBlockquote(line) {
    return /^\s{0,3}>\s?/.test(line);
  }

  //判断某行是否应中断当前段落.
  function startsBlock(line, nextLine) {
    if (isHeading(line) || isFence(line) || isDivider(line) || isBlockquote(line)) {
      return true;
    }
    if (matchListLine(line) !== null) {
      return true;
    }
    return Boolean(line.includes("|") && nextLine !== undefined && isTableSeparator(nextLine));
  }

  //解析完整Markdown文档为块数组,保留多级列表缩进与编号层级.
  function parseMarkdown(markdown) {
    const lines = String(markdown ?? "").replace(/\r\n?/g, "\n").split("\n");
    const blocks = [];
    let lineIndex = 0;

    while (lineIndex < lines.length) {
      const line = lines[lineIndex];
      if (!line.trim()) {
        lineIndex += 1;
        continue;
      }

      const fenceMatch = line.match(/^\s*(`{3,}|~{3,})(.*)$/);
      if (fenceMatch) {
        const fenceMarker = fenceMatch[1];
        const fenceCharacter = fenceMarker[0];
        const fenceLength = fenceMarker.length;
        const language = fenceMatch[2].trim();
        const codeLines = [];
        let closed = false;
        lineIndex += 1;

        while (lineIndex < lines.length) {
          const closingMatch = lines[lineIndex].match(/^\s*(`{3,}|~{3,})\s*$/);
          if (closingMatch && closingMatch[1][0] === fenceCharacter && closingMatch[1].length >= fenceLength) {
            closed = true;
            lineIndex += 1;
            break;
          }
          codeLines.push(lines[lineIndex]);
          lineIndex += 1;
        }

        const block = createBlock("code");
        block.language = language;
        block.text = codeLines.join("\n");
        if (!closed && block.text) {
          block.text += "\n";
        }
        blocks.push(block);
        continue;
      }

      const headingMatch = line.match(/^\s{0,3}(#{1,6})\s+(.*)$/);
      if (headingMatch) {
        const block = createBlock("heading");
        block.level = headingMatch[1].length;
        block.text = headingMatch[2].trim();
        blocks.push(block);
        lineIndex += 1;
        continue;
      }

      if (isDivider(line)) {
        blocks.push(createBlock("divider"));
        lineIndex += 1;
        continue;
      }

      if (isBlockquote(line)) {
        const quoteLines = [];
        while (lineIndex < lines.length) {
          const quoteMatch = lines[lineIndex].match(/^\s{0,3}>\s?(.*)$/);
          if (!quoteMatch) {
            break;
          }
          quoteLines.push(quoteMatch[1]);
          lineIndex += 1;
        }
        const block = createBlock("quote");
        block.text = quoteLines.join("\n");
        blocks.push(block);
        continue;
      }

      const firstListLine = matchListLine(line);
      if (firstListLine) {
        const items = [];
        while (lineIndex < lines.length) {
          const listLine = matchListLine(lines[lineIndex]);
          if (!listLine) {
            break;
          }
          items.push(createListItem(listLine.text, listLine.ordered, listLine.indentSpaces));
          lineIndex += 1;
        }
        const block = createBlock("list");
        block.items = items;
        blocks.push(block);
        continue;
      }

      if (line.includes("|") && lineIndex + 1 < lines.length && isTableSeparator(lines[lineIndex + 1])) {
        const headers = splitTableRow(line);
        const rows = [];
        lineIndex += 2;

        while (lineIndex < lines.length && lines[lineIndex].trim() && lines[lineIndex].includes("|")) {
          rows.push(splitTableRow(lines[lineIndex]));
          lineIndex += 1;
        }

        const columnCount = Math.max(1, headers.length, ...rows.map((row) => row.length));
        const block = createBlock("table");
        block.headers = Array.from({ length: columnCount }, (_, index) => headers[index] ?? "");
        block.rows = rows.length > 0
          ? rows.map((row) => Array.from({ length: columnCount }, (_, index) => row[index] ?? ""))
          : [Array.from({ length: columnCount }, () => "")];
        blocks.push(block);
        continue;
      }

      const paragraphLines = [line];
      lineIndex += 1;
      while (lineIndex < lines.length) {
        const nextLine = lines[lineIndex];
        if (!nextLine.trim() || startsBlock(nextLine, lines[lineIndex + 1])) {
          break;
        }
        paragraphLines.push(nextLine);
        lineIndex += 1;
      }

      const block = createBlock("paragraph");
      block.text = paragraphLines.join("\n");
      blocks.push(block);
    }

    return blocks;
  }

  //根据输入内容自适应文本域高度.
  function autoResizeTextarea(textarea) {
    if (!textarea) {
      return;
    }
    textarea.style.height = "auto";
    textarea.style.height = `${Math.max(38, textarea.scrollHeight)}px`;
  }

  //刷新编辑区所有自动撑高的文本域.
  function resizeAllTextareas() {
    elements.blockStream.querySelectorAll(".inline-textarea").forEach(autoResizeTextarea);
  }

  //渲染左侧纯净H1-H3目录大纲.
  function renderOutline() {
    const headings = state.blocks.filter((block) => block.type === "heading" && block.level <= 3);
    elements.outlineCount.textContent = `${headings.length} 章`;
    elements.outlineEmpty.hidden = headings.length > 0;

    elements.outlineList.innerHTML = headings.map((block) => {
      const indentLevel = Math.max(0, block.level - 1);
      const isActive = block.blockId === state.activeOutlineBlockId;
      const titleText = block.text.trim() || "未命名标题";
      return `
        <button
          class="outline-item${isActive ? " is-active" : ""}"
          type="button"
          data-outline-block="${escapeHtml(block.blockId)}"
          data-level="${block.level}"
          style="--level-indent: ${indentLevel}"
          title="${escapeHtml(titleText)}"
        >
          <span class="outline-level">H${block.level}</span>
          <span class="outline-text">${escapeHtml(titleText)}</span>
        </button>`;
    }).join("");
  }

  //只更新目录选中高亮,避免重复重建DOM.
  function updateOutlineHighlight(activeBlockId) {
    if (state.activeOutlineBlockId === activeBlockId) {
      return;
    }
    state.activeOutlineBlockId = activeBlockId;
    elements.outlineList.querySelectorAll(".outline-item").forEach((item) => {
      item.classList.toggle("is-active", item.dataset.outlineBlock === activeBlockId);
    });
  }

  //在滚动时自动高亮当前所在章节.
  function syncOutlineOnScroll() {
    const containerTop = elements.scrollViewport.getBoundingClientRect().top;
    const selector = state.view === "preview" ? "[data-preview-block]" : ".stream-block[data-block-type='heading']";
    const candidates = Array.from(elements.scrollViewport.querySelectorAll(selector));
    let currentHeadingId = null;

    for (const element of candidates) {
      const levelAttr = element.dataset.blockLevel || element.tagName?.slice(1);
      if (Number(levelAttr) > 3) {
        continue;
      }
      const rect = element.getBoundingClientRect();
      if (rect.top - containerTop <= 120) {
        currentHeadingId = element.dataset.blockId || element.dataset.previewBlock;
      } else {
        break;
      }
    }

    if (!currentHeadingId) {
      const firstHeading = state.blocks.find((block) => block.type === "heading" && block.level <= 3);
      currentHeadingId = firstHeading?.blockId ?? null;
    }
    updateOutlineHighlight(currentHeadingId);
  }

  //计算列表项在编辑区显示的逻辑缩进级别.
  function getVisualIndentLevel(indentSpaces) {
    if (indentSpaces <= 0) {
      return 0;
    }
    return Math.min(4, Math.max(1, Math.round(indentSpaces / 2.5)));
  }

  //渲染单块内部的原地编辑表单.
  function renderStreamBlockBody(block) {
    if (block.type === "heading") {
      const options = Array.from({ length: 6 }, (_, index) => {
        const level = index + 1;
        return `<option value="${level}"${block.level === level ? " selected" : ""}>H${level}</option>`;
      }).join("");
      return `
        <div class="heading-edit-row">
          <select class="inline-select" data-field="level" aria-label="标题级别">${options}</select>
          <input class="inline-input heading-input" data-level="${block.level}" data-field="text" type="text" value="${escapeHtml(block.text)}" placeholder="输入章节标题...">
        </div>`;
    }

    if (block.type === "paragraph") {
      return `<textarea class="inline-textarea" data-field="text" rows="1" placeholder="输入正文规则...">${escapeHtml(block.text)}</textarea>`;
    }

    if (block.type === "quote") {
      return `<textarea class="inline-textarea inline-textarea--quote" data-field="text" rows="1" placeholder="输入引用或重点提示...">${escapeHtml(block.text)}</textarea>`;
    }

    if (block.type === "code") {
      return `
        <div class="code-edit-wrap">
          <div class="code-edit-bar">
            <span>语言</span>
            <input class="code-lang-input" data-field="language" type="text" value="${escapeHtml(block.language)}" placeholder="cpp / lua / yaml">
          </div>
          <textarea class="inline-textarea inline-textarea--code" data-field="text" rows="2" spellcheck="false" placeholder="输入代码或示例...">${escapeHtml(block.text)}</textarea>
        </div>`;
    }

    if (block.type === "divider") {
      return `<div class="divider-line-preview" aria-label="Markdown 分隔线"></div>`;
    }

    if (block.type === "list") {
      const markers = computeListDisplayMarkers(block.items);
      const rows = block.items.map((item, index) => {
        const visualIndent = getVisualIndentLevel(item.indentSpaces);
        const markerLabel = item.ordered ? markers[index] : "•";
        return `
          <div class="list-item-row" data-list-index="${index}" style="--item-indent: ${visualIndent}">
            <button class="list-marker-btn" type="button" data-block-action="toggle-list-marker" data-index="${index}" title="切换有序 1. / 无序 -">${markerLabel}</button>
            <input class="list-item-input" data-field="list-item" data-index="${index}" type="text" value="${escapeHtml(item.text)}" placeholder="输入条款内容 (Tab 缩进 / Enter 换行)...">
            <div class="list-item-tools">
              <button class="mini-btn" type="button" data-block-action="outdent-list-item" data-index="${index}" title="减少缩进 (Shift+Tab)">←</button>
              <button class="mini-btn" type="button" data-block-action="indent-list-item" data-index="${index}" title="增加缩进 (Tab)">→</button>
              <button class="mini-btn mini-btn--danger" type="button" data-block-action="remove-list-item" data-index="${index}" title="删除此条">×</button>
            </div>
          </div>`;
      }).join("");

      return `
        <div class="list-items-stack">${rows}</div>
        <div class="list-footer-row">
          <button class="btn btn--small" type="button" data-block-action="add-list-item">+ 新增条目</button>
          <span class="list-hint">点击序号切换 1. / •, Tab/Shift+Tab 调整层级</span>
        </div>`;
    }

    if (block.type === "table") {
      const headerCells = block.headers.map((header, index) => `
        <th>
          <input class="table-cell-input" data-field="table-header" data-index="${index}" type="text" value="${escapeHtml(header)}" placeholder="列 ${index + 1}">
        </th>`).join("");
      const bodyRows = block.rows.map((row, rowIndex) => {
        const cells = row.map((cell, columnIndex) => `
          <td>
            <input class="table-cell-input" data-field="table-cell" data-row="${rowIndex}" data-column="${columnIndex}" type="text" value="${escapeHtml(cell)}" placeholder="单元格">
          </td>`).join("");
        return `<tr>${cells}<td><button class="mini-btn mini-btn--danger" type="button" data-block-action="remove-table-row" data-row="${rowIndex}" title="删除行">×</button></td></tr>`;
      }).join("");

      return `
        <div class="table-editor-wrap">
          <table>
            <thead><tr>${headerCells}<th></th></tr></thead>
            <tbody>${bodyRows}</tbody>
          </table>
        </div>
        <div class="table-tools-row">
          <button class="btn btn--small" type="button" data-block-action="add-table-row">+ 添加行</button>
          <button class="btn btn--small" type="button" data-block-action="add-table-column">+ 添加列</button>
          <button class="btn btn--small" type="button" data-block-action="remove-table-column">删末列</button>
        </div>`;
    }

    return "";
  }

  //生成块间悬停「+ 插入」条HTML.
  function renderInterInsertBar(insertIndex) {
    const isOpen = state.openInsertIndex === insertIndex;
    const menuHtml = isOpen
      ? `<div class="inter-insert-menu" data-insert-index="${insertIndex}">
          ${BLOCK_TYPES.map((type) => `<button class="btn btn--small" type="button" data-insert-type="${type}" data-insert-index="${insertIndex}">${BLOCK_LABELS[type]}</button>`).join("")}
        </div>`
      : "";

    return `
      <div class="inter-insert${isOpen ? " is-open" : ""}" data-insert-slot="${insertIndex}">
        <div class="inter-insert-line" aria-hidden="true"></div>
        <button class="inter-insert-trigger" type="button" data-toggle-insert="${insertIndex}" title="在此处插入内容块" aria-expanded="${isOpen}">+</button>
        ${menuHtml}
      </div>`;
  }

  //渲染整卷块流编辑区.
  function renderBlockStream() {
    if (state.blocks.length === 0) {
      elements.blockStream.innerHTML = `
        <div class="empty-state">
          <div class="empty-state-title">宣卷尚为空白</div>
          <div class="empty-state-text">点击下方按钮, 从第一个标题或段落开始撰写.</div>
        </div>`;
      return;
    }

    const fragments = [renderInterInsertBar(0)];
    state.blocks.forEach((block, index) => {
      const focused = block.blockId === state.focusedBlockId;
      const levelAttr = block.type === "heading" ? ` data-block-level="${block.level}"` : "";
      const labelText = block.type === "heading" ? `H${block.level} 标题` : BLOCK_LABELS[block.type];

      fragments.push(`
        <div class="stream-block${focused ? " is-focused" : ""}" data-block-id="${escapeHtml(block.blockId)}" data-block-type="${block.type}"${levelAttr}>
          <div class="stream-block-top">
            <div class="stream-block-meta">
              <span class="block-kind-tag">${index + 1} · ${labelText}</span>
            </div>
            <div class="stream-block-actions">
              <button class="mini-btn" type="button" data-block-action="move-up" title="上移">↑</button>
              <button class="mini-btn" type="button" data-block-action="move-down" title="下移">↓</button>
              <button class="mini-btn" type="button" data-block-action="duplicate" title="复制整块">⧉</button>
              <button class="mini-btn mini-btn--danger" type="button" data-block-action="delete" title="删除此块">×</button>
            </div>
          </div>
          ${renderStreamBlockBody(block)}
        </div>`);
      fragments.push(renderInterInsertBar(index + 1));
    });

    elements.blockStream.innerHTML = fragments.join("\n");
    window.requestAnimationFrame(resizeAllTextareas);
  }

  //仅高亮当前聚焦块,避免编辑中重建输入框失焦.
  function updateFocusedBlockClass(blockId) {
    if (state.focusedBlockId === blockId) {
      return;
    }
    state.focusedBlockId = blockId;
    elements.blockStream.querySelectorAll(".stream-block").forEach((element) => {
      element.classList.toggle("is-focused", element.dataset.blockId === blockId);
    });
  }

  //同步源码卷文本内容,若用户正在源码输入框打字则不强行覆写.
  function renderSource(force = false) {
    if (!force && document.activeElement === elements.markdownSource) {
      return;
    }
    elements.markdownSource.value = serializeDocument();
  }

  //将源码卷编辑结果双向解析回块结构.
  function syncBlocksFromSource(triggerSave = true) {
    const parsedBlocks = parseMarkdown(elements.markdownSource.value);
    state.blocks = parsedBlocks;
    if (!state.blocks.some((block) => block.blockId === state.focusedBlockId)) {
      state.focusedBlockId = state.blocks[0]?.blockId ?? null;
    }
    renderOutline();
    renderBlockStream();
    renderPreview();
    updateStats();
    if (triggerSave) {
      scheduleSave();
    }
  }

  //刷新顶部眉批与底栏统计数字.
  function updateStats() {
    const characterCount = serializeDocument().length;
    const headingCount = state.blocks.filter((block) => block.type === "heading" && block.level <= 3).length;
    const summary = `${headingCount} 章 · ${state.blocks.length} 块 · ${characterCount} 字`;
    elements.folioFilename.textContent = state.documentName;
    elements.folioStats.textContent = summary;
    elements.documentStats.textContent = summary;
  }

  //全量重绘所有视图区域.
  function renderAll(forceSource = true) {
    renderOutline();
    renderBlockStream();
    renderPreview();
    renderSource(forceSource);
    updateStats();
  }

  //局部内容改动后的轻量同步.
  function refreshAfterInlineEdit() {
    renderOutline();
    renderPreview();
    renderSource(false);
    updateStats();
    scheduleSave();
  }

  //在指定位置插入一个新内容块并自动聚焦输入控件.
  function insertBlockAt(type, insertIndex) {
    if (!Object.prototype.hasOwnProperty.call(BLOCK_LABELS, type)) {
      return;
    }
    const block = createBlock(type);
    const clampedIndex = Math.max(0, Math.min(state.blocks.length, insertIndex));
    state.blocks.splice(clampedIndex, 0, block);
    state.focusedBlockId = block.blockId;
    state.openInsertIndex = null;
    renderAll();
    scheduleSave();

    window.requestAnimationFrame(() => {
      const blockEl = elements.blockStream.querySelector(`.stream-block[data-block-id="${CSS.escape(block.blockId)}"]`);
      if (blockEl) {
        blockEl.scrollIntoView({ block: "nearest", behavior: "smooth" });
        const focusTarget = blockEl.querySelector("input, textarea");
        if (focusTarget) {
          focusTarget.focus();
        }
      }
    });
  }

  //复制指定内容块到其正下方.
  function duplicateBlock(blockId) {
    const index = state.blocks.findIndex((block) => block.blockId === blockId);
    if (index < 0) {
      return;
    }
    const duplicate = JSON.parse(JSON.stringify(state.blocks[index]));
    duplicate.blockId = createBlockId();
    state.blocks.splice(index + 1, 0, duplicate);
    state.focusedBlockId = duplicate.blockId;
    renderAll();
    scheduleSave();
  }

  //删除指定内容块并聚焦相邻块.
  function deleteBlock(blockId) {
    const index = state.blocks.findIndex((block) => block.blockId === blockId);
    if (index < 0) {
      return;
    }
    if (!window.confirm("确定删除这一内容块?")) {
      return;
    }
    state.blocks.splice(index, 1);
    const neighbor = state.blocks[Math.min(index, state.blocks.length - 1)];
    state.focusedBlockId = neighbor?.blockId ?? null;
    state.openInsertIndex = null;
    renderAll();
    scheduleSave();
  }

  //上移或下移内容块.
  function moveBlock(blockId, offset) {
    const index = state.blocks.findIndex((block) => block.blockId === blockId);
    const targetIndex = index + offset;
    if (index < 0 || targetIndex < 0 || targetIndex >= state.blocks.length) {
      return;
    }
    const current = state.blocks[index];
    state.blocks[index] = state.blocks[targetIndex];
    state.blocks[targetIndex] = current;
    state.focusedBlockId = blockId;
    renderAll();
    scheduleSave();

    window.requestAnimationFrame(() => {
      const blockEl = elements.blockStream.querySelector(`.stream-block[data-block-id="${CSS.escape(blockId)}"]`);
      if (blockEl) {
        blockEl.scrollIntoView({ block: "nearest" });
      }
    });
  }

  //在列表块中调整单条目的缩进空格数.
  function adjustListItemIndent(block, itemIndex, deltaDirection) {
    const item = block.items[itemIndex];
    if (!item) {
      return false;
    }
    if (deltaDirection > 0) {
      const previousItem = block.items[itemIndex - 1];
      const step = item.indentSpaces === 0 && previousItem && previousItem.ordered ? 3 : 2;
      const nextIndent = Math.min(12, item.indentSpaces + step);
      if (nextIndent === item.indentSpaces) {
        return false;
      }
      item.indentSpaces = nextIndent;
      return true;
    }
    if (item.indentSpaces <= 0) {
      return false;
    }
    item.indentSpaces = item.indentSpaces <= 3 ? 0 : item.indentSpaces - 2;
    return true;
  }

  //聚焦到指定列表块的指定条目输入框.
  function focusListItemInput(blockId, itemIndex) {
    window.requestAnimationFrame(() => {
      const blockEl = elements.blockStream.querySelector(`.stream-block[data-block-id="${CSS.escape(blockId)}"]`);
      const input = blockEl?.querySelector(`.list-item-input[data-index="${itemIndex}"]`);
      if (input) {
        input.focus();
        const end = input.value.length;
        input.setSelectionRange(end, end);
      }
    });
  }

  //处理块流内部输入框的实时更新.
  function handleStreamInput(event) {
    const blockEl = event.target.closest(".stream-block");
    if (!blockEl) {
      return;
    }
    const block = getBlockById(blockEl.dataset.blockId);
    const field = event.target.dataset.field;
    if (!block || !field) {
      return;
    }

    updateFocusedBlockClass(block.blockId);

    if (field === "text") {
      block.text = event.target.value;
      if (event.target.tagName === "TEXTAREA") {
        autoResizeTextarea(event.target);
      }
    } else if (field === "level") {
      block.level = clampHeadingLevel(event.target.value);
      renderBlockStream();
    } else if (field === "language") {
      block.language = event.target.value;
    } else if (field === "list-item") {
      const itemIndex = Number(event.target.dataset.index);
      if (Number.isInteger(itemIndex) && block.items[itemIndex]) {
        block.items[itemIndex].text = event.target.value;
      }
    } else if (field === "table-header") {
      const columnIndex = Number(event.target.dataset.index);
      if (Number.isInteger(columnIndex) && block.headers[columnIndex] !== undefined) {
        block.headers[columnIndex] = event.target.value;
      }
    } else if (field === "table-cell") {
      const rowIndex = Number(event.target.dataset.row);
      const columnIndex = Number(event.target.dataset.column);
      if (Number.isInteger(rowIndex) && Number.isInteger(columnIndex) && block.rows[rowIndex]?.[columnIndex] !== undefined) {
        block.rows[rowIndex][columnIndex] = event.target.value;
      }
    }

    refreshAfterInlineEdit();
  }

  //处理列表项内的Tab缩进,Enter续行与Backspace退格合并.
  function handleStreamKeydown(event) {
    if (!event.target.classList.contains("list-item-input")) {
      return;
    }
    const blockEl = event.target.closest(".stream-block");
    const block = blockEl ? getBlockById(blockEl.dataset.blockId) : null;
    const itemIndex = Number(event.target.dataset.index);
    if (!block || block.type !== "list" || !Number.isInteger(itemIndex) || !block.items[itemIndex]) {
      return;
    }

    if (event.key === "Tab") {
      event.preventDefault();
      if (adjustListItemIndent(block, itemIndex, event.shiftKey ? -1 : 1)) {
        renderAll();
        scheduleSave();
        focusListItemInput(block.blockId, itemIndex);
      }
      return;
    }

    if (event.key === "Enter" && !event.ctrlKey && !event.metaKey) {
      event.preventDefault();
      const current = block.items[itemIndex];
      block.items.splice(itemIndex + 1, 0, createListItem("", current.ordered, current.indentSpaces));
      renderAll();
      scheduleSave();
      focusListItemInput(block.blockId, itemIndex + 1);
      return;
    }

    if (event.key === "Backspace" && event.target.value === "") {
      const current = block.items[itemIndex];
      if (current.indentSpaces > 0) {
        event.preventDefault();
        adjustListItemIndent(block, itemIndex, -1);
        renderAll();
        scheduleSave();
        focusListItemInput(block.blockId, itemIndex);
        return;
      }
      if (block.items.length > 1) {
        event.preventDefault();
        block.items.splice(itemIndex, 1);
        const focusIndex = Math.max(0, itemIndex - 1);
        renderAll();
        scheduleSave();
        focusListItemInput(block.blockId, focusIndex);
      }
    }
  }

  //处理块流内按钮,插块菜单与列表/表格操作.
  function handleStreamClick(event) {
    const insertTypeBtn = event.target.closest("[data-insert-type]");
    if (insertTypeBtn) {
      insertBlockAt(insertTypeBtn.dataset.insertType, Number(insertTypeBtn.dataset.insertIndex));
      return;
    }

    const toggleInsertBtn = event.target.closest("[data-toggle-insert]");
    if (toggleInsertBtn) {
      const slotIndex = Number(toggleInsertBtn.dataset.toggleInsert);
      state.openInsertIndex = state.openInsertIndex === slotIndex ? null : slotIndex;
      renderBlockStream();
      return;
    }

    const blockEl = event.target.closest(".stream-block");
    if (!blockEl) {
      return;
    }
    const block = getBlockById(blockEl.dataset.blockId);
    if (!block) {
      return;
    }

    updateFocusedBlockClass(block.blockId);

    const actionButton = event.target.closest("[data-block-action]");
    if (!actionButton) {
      return;
    }

    const action = actionButton.dataset.blockAction;
    if (action === "move-up") {
      moveBlock(block.blockId, -1);
    } else if (action === "move-down") {
      moveBlock(block.blockId, 1);
    } else if (action === "duplicate") {
      duplicateBlock(block.blockId);
    } else if (action === "delete") {
      deleteBlock(block.blockId);
    } else if (action === "toggle-list-marker") {
      const idx = Number(actionButton.dataset.index);
      if (block.items[idx]) {
        block.items[idx].ordered = !block.items[idx].ordered;
        renderAll();
        scheduleSave();
        focusListItemInput(block.blockId, idx);
      }
    } else if (action === "indent-list-item" || action === "outdent-list-item") {
      const idx = Number(actionButton.dataset.index);
      if (adjustListItemIndent(block, idx, action === "indent-list-item" ? 1 : -1)) {
        renderAll();
        scheduleSave();
        focusListItemInput(block.blockId, idx);
      }
    } else if (action === "add-list-item") {
      const lastItem = block.items[block.items.length - 1];
      block.items.push(createListItem("", lastItem?.ordered ?? false, lastItem?.indentSpaces ?? 0));
      renderAll();
      scheduleSave();
      focusListItemInput(block.blockId, block.items.length - 1);
    } else if (action === "remove-list-item") {
      const idx = Number(actionButton.dataset.index);
      if (block.items.length > 1 && Number.isInteger(idx)) {
        block.items.splice(idx, 1);
        renderAll();
        scheduleSave();
      }
    } else if (action === "add-table-row") {
      block.rows.push(Array.from({ length: block.headers.length }, () => ""));
      renderAll();
      scheduleSave();
    } else if (action === "remove-table-row") {
      const rowIndex = Number(actionButton.dataset.row);
      if (block.rows.length > 1 && Number.isInteger(rowIndex)) {
        block.rows.splice(rowIndex, 1);
        renderAll();
        scheduleSave();
      }
    } else if (action === "add-table-column") {
      block.headers.push("");
      block.rows.forEach((row) => row.push(""));
      renderAll();
      scheduleSave();
    } else if (action === "remove-table-column") {
      if (block.headers.length > 1) {
        block.headers.pop();
        block.rows.forEach((row) => row.pop());
        renderAll();
        scheduleSave();
      }
    }
  }

  //点击左侧目录项时定位至对应章节并保持高亮.
  function handleOutlineClick(event) {
    const button = event.target.closest("[data-outline-block]");
    if (!button) {
      return;
    }
    const blockId = button.dataset.outlineBlock;
    const block = getBlockById(blockId);
    if (!block) {
      return;
    }

    updateOutlineHighlight(blockId);
    state.focusedBlockId = blockId;

    if (state.view === "source") {
      setView("edit", true);
    }

    window.requestAnimationFrame(() => {
      if (state.view === "preview") {
        const target = elements.markdownPreview.querySelector(`[data-preview-block="${CSS.escape(blockId)}"]`);
        target?.scrollIntoView({ block: "start", behavior: "smooth" });
      } else {
        const target = elements.blockStream.querySelector(`.stream-block[data-block-id="${CSS.escape(blockId)}"]`);
        if (target) {
          target.scrollIntoView({ block: "start", behavior: "smooth" });
          const input = target.querySelector(".heading-input");
          input?.focus({ preventScroll: true });
        }
      }
    });
  }

  //切换编辑卷,预览卷与源码卷.
  function setView(view, persist = true) {
    const previousView = state.view;
    if (previousView === "source" && view !== "source") {
      window.clearTimeout(sourceSyncTimer);
      syncBlocksFromSource(false);
    }

    state.view = ["edit", "preview", "source"].includes(view) ? view : "edit";
    const tabs = [
      { el: elements.editTab, viewEl: elements.editView, active: state.view === "edit" },
      { el: elements.previewTab, viewEl: elements.previewView, active: state.view === "preview" },
      { el: elements.sourceTab, viewEl: elements.sourceView, active: state.view === "source" }
    ];

    tabs.forEach(({ el, viewEl, active }) => {
      el.setAttribute("aria-selected", String(active));
      el.tabIndex = active ? 0 : -1;
      viewEl.hidden = !active;
    });

    if (state.view === "edit") {
      elements.folioSubtitle.textContent = "整卷块流原地编辑";
      window.requestAnimationFrame(resizeAllTextareas);
    } else if (state.view === "preview") {
      elements.folioSubtitle.textContent = "宣纸成卷排版预览";
      renderPreview();
    } else {
      elements.folioSubtitle.textContent = "Markdown 源码双向直编";
      renderSource(true);
    }

    if (persist) {
      saveState(false);
    }
  }

  //支持顶部三联切换键鼠方向键操作.
  function handleViewTabKeydown(event) {
    const order = ["edit", "preview", "source"];
    const tabMap = { edit: elements.editTab, preview: elements.previewTab, source: elements.sourceTab };
    if (!["ArrowLeft", "ArrowRight", "Home", "End"].includes(event.key)) {
      return;
    }
    event.preventDefault();
    let nextView = state.view;
    const currentIndex = order.indexOf(state.view);
    if (event.key === "Home") {
      nextView = order[0];
    } else if (event.key === "End") {
      nextView = order[order.length - 1];
    } else if (event.key === "ArrowLeft") {
      nextView = order[(currentIndex + order.length - 1) % order.length];
    } else if (event.key === "ArrowRight") {
      nextView = order[(currentIndex + 1) % order.length];
    }
    setView(nextView);
    tabMap[nextView].focus();
  }

  //规范化导出文件名.
  function normalizeFileName(value) {
    const cleaned = String(value ?? "")
      .replace(/[<>:"/\\|?*\u0000-\u001f]/g, "-")
      .trim();
    const fileName = cleaned || "AGENTS.md";
    return /\.md$/i.test(fileName) ? fileName : `${fileName}.md`;
  }

  //离线模式下通过Blob下载Markdown文件.
  function downloadMarkdown(markdown, fileName) {
    const blob = new Blob([markdown], { type: "text/markdown;charset=utf-8" });
    const url = URL.createObjectURL(blob);
    const anchor = document.createElement("a");
    anchor.href = url;
    anchor.download = fileName;
    document.body.append(anchor);
    anchor.click();
    anchor.remove();
    window.setTimeout(() => URL.revokeObjectURL(url), 1000);
  }

  //离线保存导出到本地文件.
  async function exportDocument() {
    const markdown = serializeDocument();
    const fileName = normalizeFileName(state.documentName);

    if (typeof window.showSaveFilePicker === "function") {
      try {
        const fileHandle = await window.showSaveFilePicker({
          suggestedName: fileName,
          types: [{
            description: "Markdown",
            accept: { "text/markdown": [".md"] }
          }]
        });
        const writable = await fileHandle.createWritable();
        await writable.write(markdown);
        await writable.close();
        showToast(`已导出 ${fileName}`);
        return;
      } catch (error) {
        if (error && error.name === "AbortError") {
          return;
        }
      }
    }

    downloadMarkdown(markdown, fileName);
    showToast(`已导出 ${fileName}`);
  }

  //复制文本到剪贴板并兼容非HTTPS环境.
  async function copyText(text) {
    if (navigator.clipboard && window.isSecureContext) {
      await navigator.clipboard.writeText(text);
      return;
    }
    const textarea = document.createElement("textarea");
    textarea.value = text;
    textarea.style.position = "fixed";
    textarea.style.opacity = "0";
    document.body.append(textarea);
    textarea.select();
    const copied = document.execCommand("copy");
    textarea.remove();
    if (!copied) {
      throw new Error("Copy failed");
    }
  }

  //复制当前完整Markdown源码.
  async function copyMarkdown() {
    if (state.view === "source") {
      syncBlocksFromSource(false);
    }
    try {
      await copyText(serializeDocument());
      showToast("已复制 Markdown 源码");
    } catch (error) {
      showToast("复制失败, 请切换到源码卷手动复制");
    }
  }

  //从外部选择的Markdown文件导入内容.
  async function importMarkdownFile(file) {
    if (!file) {
      return;
    }
    if (state.blocks.length > 0 && !window.confirm("导入会替换当前编辑器中的内容, 是否继续?")) {
      return;
    }

    try {
      const markdown = await file.text();
      const blocks = parseMarkdown(markdown);
      state.blocks = blocks;
      state.focusedBlockId = blocks[0]?.blockId ?? null;
      state.activeOutlineBlockId = blocks.find((block) => block.type === "heading" && block.level <= 3)?.blockId ?? null;
      renderAll(true);
      scheduleSave();
      showToast(`已导入 ${blocks.length} 个内容块`);
    } catch (error) {
      showToast("导入失败, 请选择有效的 Markdown 文本文件");
    }
  }

  //在当前聚焦块之后快速插入一个段落.
  function insertParagraphAfterFocused() {
    const focusedIndex = state.blocks.findIndex((block) => block.blockId === state.focusedBlockId);
    const insertIndex = focusedIndex >= 0 ? focusedIndex + 1 : state.blocks.length;
    if (state.view !== "edit") {
      setView("edit", true);
    }
    insertBlockAt("paragraph", insertIndex);
  }

  //切换顶栏快捷键浮层显示状态.
  function setHelpOpen(open) {
    elements.helpPopover.hidden = !open;
    elements.helpButton.setAttribute("aria-expanded", String(open));
  }

  //处理全局快捷键.
  function handleGlobalKeydown(event) {
    if (event.key === "Escape") {
      setHelpOpen(false);
      if (state.openInsertIndex !== null) {
        state.openInsertIndex = null;
        renderBlockStream();
      }
      return;
    }
    if ((event.ctrlKey || event.metaKey) && event.key.toLowerCase() === "s") {
      event.preventDefault();
      saveToProject();
      return;
    }
    if ((event.ctrlKey || event.metaKey) && event.key === "Enter") {
      event.preventDefault();
      insertParagraphAfterFocused();
      return;
    }
    if (event.altKey && (event.key === "ArrowUp" || event.key === "ArrowDown")) {
      if (state.focusedBlockId && state.view === "edit") {
        event.preventDefault();
        moveBlock(state.focusedBlockId, event.key === "ArrowUp" ? -1 : 1);
      }
    }
  }

  //绑定界面所有交互事件.
  function bindEvents() {
    elements.outlineList.addEventListener("click", handleOutlineClick);
    elements.scrollViewport.addEventListener("scroll", syncOutlineOnScroll, { passive: true });

    elements.blockStream.addEventListener("input", handleStreamInput);
    elements.blockStream.addEventListener("keydown", handleStreamKeydown);
    elements.blockStream.addEventListener("click", handleStreamClick);
    elements.blockStream.addEventListener("focusin", (event) => {
      const blockEl = event.target.closest(".stream-block");
      if (blockEl) {
        updateFocusedBlockClass(blockEl.dataset.blockId);
      }
    });

    elements.footerInsertPalette.addEventListener("click", (event) => {
      const button = event.target.closest("[data-add-type]");
      if (button) {
        insertBlockAt(button.dataset.addType, state.blocks.length);
      }
    });

    elements.markdownSource.addEventListener("input", () => {
      window.clearTimeout(sourceSyncTimer);
      sourceSyncTimer = window.setTimeout(() => syncBlocksFromSource(true), 320);
    });
    elements.markdownSource.addEventListener("blur", () => {
      if (state.view === "source") {
        window.clearTimeout(sourceSyncTimer);
        syncBlocksFromSource(true);
      }
    });

    elements.viewTabs.addEventListener("click", (event) => {
      const tab = event.target.closest("[data-view]");
      if (tab) {
        setView(tab.dataset.view);
      }
    });
    elements.viewTabs.addEventListener("keydown", handleViewTabKeydown);

    elements.saveButton.addEventListener("click", saveToProject);
    elements.reloadButton.addEventListener("click", reloadProjectDocument);
    elements.importButton.addEventListener("click", () => elements.fileInput.click());
    elements.fileInput.addEventListener("change", async () => {
      const file = elements.fileInput.files?.[0];
      elements.fileInput.value = "";
      await importMarkdownFile(file);
    });
    elements.copyMarkdownButton.addEventListener("click", copyMarkdown);

    elements.autoSaveToggle.addEventListener("change", () => {
      state.autoSave = elements.autoSaveToggle.checked;
      persistAutoSavePreference();
      if (state.autoSave && state.dirty) {
        saveToProject();
      } else if (!state.autoSave) {
        setSaveStatus("自动保存已关闭", "idle");
      }
    });

    elements.helpButton.addEventListener("click", (event) => {
      event.stopPropagation();
      setHelpOpen(elements.helpPopover.hidden);
    });
    elements.helpCloseButton.addEventListener("click", () => setHelpOpen(false));
    document.addEventListener("click", (event) => {
      if (!elements.helpPopover.hidden && !elements.helpPopover.contains(event.target) && event.target !== elements.helpButton) {
        setHelpOpen(false);
      }
      if (state.openInsertIndex !== null && !event.target.closest(".inter-insert")) {
        state.openInsertIndex = null;
        renderBlockStream();
      }
    });

    document.addEventListener("keydown", handleGlobalKeydown);
    window.addEventListener("resize", resizeAllTextareas);
    window.addEventListener("beforeunload", (event) => {
      if (!state.dirty) {
        return;
      }
      event.preventDefault();
      event.returnValue = "";
    });
    document.addEventListener("visibilitychange", () => {
      if (document.visibilityState === "hidden" && state.dirty && state.projectConnected && state.autoSave) {
        saveToProject();
      }
    });
  }

  //初始化编辑器状态与数据连接.
  async function initialize() {
    loadAutoSavePreference();
    bindEvents();
    setView("edit", false);
    updateConnectionUI();
    renderAll(true);
    await initializeDocument();
  }

  initialize();
})();
