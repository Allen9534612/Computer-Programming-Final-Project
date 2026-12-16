// 這個檔案要貼到 Google 試算表的 Apps Script 編輯器裡（不是在這台電腦上執行）。
// 設定步驟請見專案 README.md。
// 每次改完這個檔案，記得要「部署→管理部署作業→編輯→版本選新版本→部署」才會生效，
// 單純在編輯器存檔不會更新已經部署的網址。

var SECRET_TOKEN = "請改成你自己設定的密鑰（不要使用這段提示文字）"; // 要跟 config/sync_config.txt 裡的 TOKEN 一致
var SHEET_NAME = "發票登記&代墊報帳紀錄"; // C++ 程式附加同步新發票用的工作表（人工在維護的真實報帳紀錄表）
var FORM_SHEET_NAME = "表單提交";  // 別人透過網頁表單提交的資料，跟上面那張表分開存放

// 打開這個網址（瀏覽器 GET）會看到一個可以填寫的表單。
function doGet(e) {
  return HtmlService.createHtmlOutput(FORM_HTML)
    .setTitle("報帳表單")
    .addMetaTag("viewport", "width=device-width, initial-scale=1");
}

// doPost 只處理 C++ 同步工具送來的 JSON payload。
// 瀏覽器表單改用 google.script.run 呼叫 submitInvoice()，不會經過 doPost
// （因為 Apps Script 的網頁表單實際上是顯示在一個 iframe 裡，<form action=""> 這種寫法
// 送出時會送到 iframe 自己的網址而不是這個部署網址，表單一定要用 google.script.run 才可靠）。
function doPost(e) {
  try {
    return handleAppendSync(e);
  } catch (err) {
    return respondJson({ status: "error", message: err.message });
  }
}

// C++ 同步工具只會送「還沒同步過」的新發票（由 C++ 端本地記錄已同步筆數判斷，
// 這張表是人工在維護的真實報帳紀錄，不能整表清空重寫，只能附加新列）。
// 每列資料是 [品項, 墊付人, 日期, 金額]，分別對應到表格的 A(品項)、B(代墊人)、C(發票日期)、F(價格) 欄。
// 代墊人是 CLI 自由輸入的文字，不保證跟這欄下拉選單既有的選項完全一致——不一致時儲存格只會顯示
// 資料驗證警告小三角，值仍會正確寫入，不影響資料本身。
// 其餘欄位（登記日期以外、代墊人是否收款、項目類型、用於項目、預計報帳項目、備註）
// 由程式補上預設值或留白，實際分類由人工之後補。
function handleAppendSync(e) {
  var body = JSON.parse(e.postData.contents);

  if (body.token !== SECRET_TOKEN) {
    return respondJson({ status: "error", message: "unauthorized" });
  }

  var rows = body.rows;
  if (!rows || rows.length === 0) {
    return respondJson({ status: "error", message: "no rows" });
  }

  var ss = SpreadsheetApp.getActiveSpreadsheet();
  var sheet = ss.getSheetByName(SHEET_NAME);
  if (!sheet) {
    return respondJson({ status: "error", message: "找不到工作表：" + SHEET_NAME });
  }

  var today = new Date();
  var newRows = rows.map(function (r) {
    var item = r[0];
    var payer = r[1];
    var date = r[2];
    var amount = Number(r[3]);
    return [item, payer, date, today, false, amount];
  });

  // 不用 appendRow()：它是以「整張表最後一個有任何內容的儲存格」為準，
  // 但這張表後面的列即使看起來是空的，打勾框儲存格其實還是存了 FALSE 值，
  // 導致新資料被加到實際資料下面幾百列遠的地方。改成只看「品項」欄（A欄）
  // 最後一筆有資料的列，新資料就緊接在真正的最後一筆發票紀錄下面。
  var lastItemRow = findLastNonEmptyRow(sheet, 1);
  sheet.getRange(lastItemRow + 1, 1, newRows.length, 6).setValues(newRows);

  return respondJson({ status: "ok", appended: rows.length });
}

// 回傳指定欄位（1-indexed）最後一個非空白儲存格所在的列號，整欄都空白則回傳 0。
function findLastNonEmptyRow(sheet, col) {
  var lastRow = sheet.getLastRow();
  if (lastRow === 0) {
    return 0;
  }
  var values = sheet.getRange(1, col, lastRow, 1).getValues();
  for (var i = values.length - 1; i >= 0; --i) {
    if (values[i][0] !== "" && values[i][0] !== null) {
      return i + 1;
    }
  }
  return 0;
}

function respondJson(obj) {
  return ContentService
    .createTextOutput(JSON.stringify(obj))
    .setMimeType(ContentService.MimeType.JSON);
}

// 表單頁面透過 google.script.run 呼叫這個函式（不是走 doPost）。
function submitInvoice(name, date, item, amount) {
  name = (name || "").trim();
  date = (date || "").trim();
  item = (item || "").trim();
  amount = parseFloat(amount);

  if (!name || !date || !item || isNaN(amount) || amount <= 0) {
    throw new Error("請確認每個欄位都正確填寫（金額需大於 0）");
  }

  var ss = SpreadsheetApp.getActiveSpreadsheet();
  var sheet = ss.getSheetByName(FORM_SHEET_NAME);
  if (!sheet) {
    sheet = ss.insertSheet(FORM_SHEET_NAME);
    sheet.appendRow(["提交時間", "姓名", "日期", "品項", "金額"]);
  }
  sheet.appendRow([new Date(), name, date, item, amount]);

  return "ok";
}

var FORM_HTML = `<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>報帳表單</title>
  <style>
    body {
      font-family: -apple-system, "Microsoft JhengHei", sans-serif;
      max-width: 480px;
      margin: 40px auto;
      padding: 0 16px;
      color: #222;
    }
    h1 { font-size: 20px; }
    label { display: block; margin-top: 16px; font-weight: bold; }
    input {
      width: 100%;
      padding: 8px;
      margin-top: 4px;
      box-sizing: border-box;
      font-size: 16px;
    }
    button {
      margin-top: 24px;
      width: 100%;
      padding: 12px;
      font-size: 16px;
      background: #1a73e8;
      color: white;
      border: none;
      border-radius: 4px;
      cursor: pointer;
    }
    button:disabled { background: #9ab7e8; cursor: default; }
    button:not(:disabled):hover { background: #1558b3; }
    #errorMsg { color: #c0392b; margin-top: 12px; display: none; }
    #successArea { text-align: center; }
    #successArea h2 { color: #1a7f37; }
  </style>
</head>
<body>
  <div id="formArea">
    <h1>報帳發票填寫</h1>
    <label>姓名</label>
    <input type="text" id="name" required>

    <label>日期</label>
    <input type="date" id="date" required>

    <label>品項</label>
    <input type="text" id="item" required>

    <label>金額</label>
    <input type="number" id="amount" step="0.01" min="0.01" required>

    <button id="submitBtn" onclick="submitForm()">送出</button>
    <p id="errorMsg"></p>
  </div>

  <div id="successArea" style="display:none">
    <h2>提交成功</h2>
    <p>你的發票紀錄已送出，謝謝！</p>
    <button onclick="location.reload()">再填一筆</button>
  </div>

  <script>
    function submitForm() {
      var name = document.getElementById('name').value;
      var date = document.getElementById('date').value;
      var item = document.getElementById('item').value;
      var amount = document.getElementById('amount').value;

      var btn = document.getElementById('submitBtn');
      var errorMsg = document.getElementById('errorMsg');
      errorMsg.style.display = 'none';
      btn.disabled = true;
      btn.textContent = '送出中...';

      google.script.run
        .withSuccessHandler(function () {
          document.getElementById('formArea').style.display = 'none';
          document.getElementById('successArea').style.display = 'block';
        })
        .withFailureHandler(function (err) {
          errorMsg.textContent = err.message || '送出失敗，請確認欄位是否填寫正確。';
          errorMsg.style.display = 'block';
          btn.disabled = false;
          btn.textContent = '送出';
        })
        .submitInvoice(name, date, item, amount);
    }
  </script>
</body>
</html>`;
