# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## 工作規則

- 使用 Sonnet 模型進行開發。
- 開始任何工作前，先閱讀本檔案（CLAUDE.md）以了解專案現況與過去開發歷程。
- 完成工作後，將本次的開發歷程（做了什麼、為什麼這樣做、影響範圍）新增到下方的「開發歷程」章節。
- 以繁體中文回覆使用者。

## 專案簡介

報帳系統：C++ 負責輸入發票資料（品項、日期、金額）並存成 CSV，另一個 C++ 小工具把 CSV 裡「尚未同步過」的新紀錄附加到 Google 試算表（透過 Google Apps Script Web App，不需要 Python、不需要帳密登入，只需一次性部署）。

## 常用指令

```bash
make linux                    # 編譯兩個執行檔：bin/expense_tracker、bin/sync_to_sheets
./bin/expense_tracker         # 執行報帳系統（CLI 選單），新增/查看紀錄
./bin/sync_to_sheets          # 把 data/invoices.csv 同步到 Google 試算表
make clean                    # 清除編譯產物
```

同步工具需要 libcurl 開發套件（`libcurl4-openssl-dev`）。同步前需先依 README.md 完成 Apps Script 部署，並建立 `config/sync_config.txt`（不進版控，內含 WEBAPP_URL 與 TOKEN）。

## 架構

C++ 端是 class 版本，`src/` 只放兩個執行檔各自的入口（`main.cpp`、`sync_main.cpp`），兩邊共用與各自專屬的類別全部放在 `lib/`，由入口檔只負責建立對應類別並呼叫其入口方法（`Makefile` 用 `-Ilib` 讓 `#include "XxxApp.hpp"` 這種不帶路徑的寫法能找到 `lib/` 底下的標頭）：

- `lib/CsvCodec.hpp/.cpp`：靜態方法 `escape`、`formatAmount`、`parseLine`，處理 CSV 欄位逃脫/解析與金額格式化。CSV 欄位順序固定為「品項,墊付人,日期,金額」。
- `lib/Invoice.hpp/.cpp`：`Invoice` 類別，封裝一筆發票紀錄（item/payer/date/amount，唯讀 getter）與 `toCsvLine()`。`payer`（墊付人）是 CLI 自由輸入的文字，不限制內容。
- `lib/InvoiceCsvFile.hpp/.cpp`：`InvoiceCsvFile` 類別，管理 `data/invoices.csv`——確保檔案存在（含表頭）、`append(Invoice)` 附加一列、`readDataRows()` 讀出跳過表頭與空白列後的資料欄位；CLI 的查看功能與同步工具的讀列都共用這個類別，避免重複實作。
- `lib/ExpenseTrackerApp.hpp/.cpp`：`ExpenseTrackerApp` 類別，封裝 CLI 選單（新增/查看/離開）與輸入驗證（日期格式、金額需為正數、品項不可空白），內部持有一個 `InvoiceCsvFile` 成員。`src/main.cpp` 只建立 `ExpenseTrackerApp` 並呼叫 `run()`。
- `lib/SyncConfig.hpp/.cpp`：`SyncConfig` 類別，靜態工廠方法 `loadFrom(path)` 讀取 `config/sync_config.txt`（WEBAPP_URL、TOKEN）。
- `lib/SyncStateStore.hpp/.cpp`：`SyncStateStore` 類別，讀寫 `data/.sync_state`（本機記錄目前已同步到 CSV 第幾筆資料列，不進版控）。
- `lib/HttpClient.hpp/.cpp`：`HttpClient` 類別，包裝 libcurl 的 POST/GET，建構子/解構子負責 `curl_global_init`/`curl_global_cleanup` 的生命週期。**不能用 `CURLOPT_FOLLOWLOCATION` 自動跟隨轉址**：Apps Script 執行完 `doPost` 後會 302 轉址到一個 `script.googleusercontent.com/macros/echo?...` 的網址才是真正內容，但若自動跟隨會延用原本 POST 請求的 `Content-Type: application/json` header，導致那個網址回應失敗（會收到 Google 雲端硬碟風格的「找不到網頁」錯誤頁，而不是 JSON）。正確做法是關閉自動跟隨、自己讀 `Location` header，再用全新、不帶任何自訂 header 的乾淨請求去抓那個轉址網址，`HttpClient::fetchClean()` 就是做這件事，由 `postJson()` 在偵測到 3xx 回應時自動呼叫。
- `lib/InvoiceSyncer.hpp/.cpp`：`InvoiceSyncer` 類別，整個同步流程的協調者：用 `InvoiceCsvFile` 讀出所有資料列、用 `SyncStateStore` 判斷**只挑出「尚未同步過」的新資料列**、組成 JSON payload（`{token, rows}`）、用 `HttpClient` 送出，成功後才更新 `SyncStateStore`。這個設計是因為同步目標已經改成一張人工在維護、有既有資料的真實試算表（見下方 Code.gs 說明），不能再用「整表清空重寫」那種會洗掉別人資料的做法，必須用「只附加新資料」+「本機記錄已同步筆數」來避免重複附加。`src/sync_main.cpp` 只建立 `InvoiceSyncer` 並呼叫 `run()`。
- `appsscript/Code.gs`：要手動貼到 Google 試算表「擴充功能→Apps Script」的程式碼，這個檔案本身不會被執行/部署，只是給使用者複製貼上用的參考原始碼。同一份部署同時支援兩種用途：
  - `doGet`：瀏覽器直接打開部署網址會看到一個 HTML 報帳表單（姓名、日期、品項、金額）。**表單一定要用 `google.script.run` 呼叫伺服器端函式 `submitInvoice()` 送出，不能用純 HTML `<form action="">` 直接 POST**：Apps Script 的 `doGet` 輸出實際上是顯示在一個 iframe 裡（網址列看起來是 `.../exec`，但表單元素的 base URI 其實是 iframe 自己的網址），`<form action="">` 這種相對路徑送出時會打到 iframe 的網址而不是部署網址，導致瀏覽器填寫送出完全沒反應；`google.script.run` 是 Apps Script 官方提供、能跨這個 iframe 邊界正確呼叫到伺服器端函式的機制，才是可靠的做法。
  - `doPost`：只處理 C++ 同步工具送來的 JSON payload（`handleAppendSync`，驗證 TOKEN 後把每一列附加到 `SHEET_NAME`（目前是 `發票登記&代墊報帳紀錄`，使用者已經在手動維護的真實報帳紀錄表）的最後面，**不會清空既有資料**；這張工作表預期已經存在，找不到就回傳錯誤而不是自動建立，避免打錯名稱時默默建出一張無關的新表）。每列會填品項/代墊人（CLI 自由輸入文字，不保證跟這欄下拉選單既有選項完全一致，不一致只會顯示驗證警告小三角、不影響寫入）/發票日期/登記日期（同步當天）/代墊人是否收款（預設 false）/價格這幾欄，其餘欄位（項目類型、用於項目、預計報帳項目、備註）留白由人工之後用下拉選單補。**不能用 `sheet.appendRow()`**：它是以「整張表最後一個有任何內容的儲存格」為準決定要接在哪一列，但這張表後面即使看起來是空白列，打勾框儲存格其實還是存著 `FALSE` 值（套用打勾框格式的儲存格本身就有值，不是真正的空白），導致新資料被加到實際資料下面幾百列遠的地方（已實測踩到：資料被加到第 892 列，而非緊接在第 293 列附近的真實資料下面）。改用 `findLastNonEmptyRow(sheet, 1)` 只看「品項」欄（A 欄）最後一筆有資料的列當基準，再用 `setValues()` 寫在那之後，就不會被其他欄位裡的殘留格式值影響。
  - `submitInvoice(name, date, item, amount)`：表單專用的伺服器端函式，驗證欄位後用 `appendRow` 寫入「表單提交」工作表（跟上面同步用的工作表分開，避免互相干擾）。
- C++ 與 Apps Script 之間只靠一個共用的靜態 TOKEN 字串做簡單驗證（寫在 `Code.gs` 裡與 `config/sync_config.txt` 裡，兩邊要一致），沒有 OAuth／帳號登入流程。

## 開發歷程

- 2026-12-11：建立專案骨架。C++ 端（`src/main.cpp` + `src/Invoice.hpp`）完成發票輸入、CSV 存檔、查看紀錄功能，使用 `Makefile` 編譯；已手動測試新增多筆紀錄（含品項名稱內含逗號的情況）與查看功能皆正常，CSV 逃脫/解析正確。
- 2026-12-11：移除原本規劃的 Google 服務帳戶 + Python(gspread) 同步方案（`scripts/`、`config/`），因為使用者不想要有登入流程、也不想依賴跟 Claude 無關但仍是額外帳號設定的服務帳戶金鑰。
- 2026-12-11：改用 Google Apps Script Web App 方案重新實作同步功能：新增 `appsscript/Code.gs`（`doPost` 驗證 TOKEN 後清空重寫工作表）、新增 `src/sync_main.cpp`（用 libcurl 讀 CSV 並 POST JSON payload）、`Makefile` 新增 `bin/sync_to_sheets` 編譯目標（需連結 libcurl，已確認系統有 `libcurl4-openssl-dev`）。已用 httpbin.org 驗證過 JSON payload 格式與中文編碼正確、設定檔缺失時的錯誤訊息清楚。此方案完全不需要 Python、不需要服務帳戶金鑰、執行時不需要任何登入，只有一次性的 Apps Script 部署設定。
- 2026-12-11：排查「同步到真實 Google 試算表一直回傳 Google 雲端硬碟『找不到網頁』錯誤頁」的問題。一開始懷疑是學校 Workspace 帳號限制外部存取（使用者改用個人 Gmail 帳號重新部署仍然失敗），後來用 curl 逐步拆解才找到真正原因：Apps Script 的 `doPost` 執行完會 302 轉址到 `script.googleusercontent.com/macros/echo?...` 才是真正內容所在，但 `sync_main.cpp` 原本用 `CURLOPT_FOLLOWLOCATION` 自動跟隨轉址，而自動跟隨會延用原本 POST 請求的 `Content-Type: application/json` header 去請求那個轉址網址，導致該網址回應失敗並回傳 Drive 風格的錯誤頁。手動用兩個獨立的乾淨請求（先 POST、再對 `Location` 另外發一個不帶 header 的 GET）則成功拿到 `{"status":"ok",...}`。已修正 `src/sync_main.cpp`：關閉自動跟隨、自行讀取 `Location` 並用新的 `fetchClean()` 函式發送乾淨請求；修正後重新編譯、實測對使用者真實的 Google 試算表同步成功（`{"status":"ok","rows":2}`），並確認同步時誤寫入的測試資料已清除、試算表內容與本地 CSV 一致。
- 2026-12-11：確認學校 Workspace 帳號（`yihaosu.en13@nycu.edu.tw`）其實完全沒問題，之前懷疑的「Workspace 權限限制」是誤判，真正原因就是上面那個 curl 轉址 header 的 bug。使用者切回學校帳號重新部署後，第一次測試出現 `{"status":"error","unauthorized"}`，原因是**在 Apps Script 編輯器存檔不會自動更新已部署的網址**，部署版本是綁定在特定快照上的，改完程式碼要到「部署→管理部署作業→編輯→版本選新版本→部署」才會生效；照做後重新測試成功（`{"status":"ok","rows":2}`）。結論：之後只要在 `Code.gs` 改程式碼，記得一定要部署新版本，不然 `/exec` 網址執行的還是舊程式碼。
- 2026-12-11：新增「公開表單給別人填寫」功能。`appsscript/Code.gs` 新增 `doGet`（回傳 HTML 表單）與 `handleFormSubmit`（處理表單送出，`appendRow` 寫入新的「表單提交」工作表），`doPost` 改成依 `e.parameter.item` 是否存在來分流表單提交與 C++ CSV 同步兩種請求。刻意把表單提交的資料寫到跟 C++ 同步不同的工作表，因為 C++ 端的同步是整表清空重寫，如果寫同一張表，使用者在自己電腦跑一次 `./bin/sync_to_sheets` 就會把別人表單提交的資料全部洗掉。README.md 補上第 6 節說明怎麼把部署網址分享給別人填寫。用 curl 模擬 `application/x-www-form-urlencoded` 的 POST 測試 `handleFormSubmit` 皆成功（回應「提交成功」，試算表上也有對應的資料）。
- 2026-12-11：使用者自己在瀏覽器打開表單實際填寫送出卻完全沒反應（試算表沒有新資料），但我用 curl 模擬同樣的表單送出卻是成功的。排查後發現：Apps Script 的 `doGet` HTML 輸出在真實瀏覽器裡其實是顯示在一個 iframe 裡面（網址列顯示的是 `.../exec`，但表單元素實際的 base URI 是 iframe 自己的網址），所以 `<form method="POST" action="">` 這種相對路徑送出時，瀏覽器送到的其實是 iframe 的網址而不是部署網址，導致送出完全沒有打到我們的 `doPost`；curl 因為是直接抓裸 HTML、沒有 iframe 包裝，所以不會碰到這個問題，才會測試一直成功、掩蓋了這個問題。改用 Apps Script 官方建議的 `google.script.run`（可以跨這個 iframe 邊界正確呼叫伺服器端函式的機制）取代原本的 `<form>` 直接 POST：新增 `submitInvoice()` 伺服器端函式取代 `handleFormSubmit`，`doPost` 改回只處理 C++ CSV 同步（移除 `e.parameter` 分流邏輯），表單頁面改成純按鈕 + JS 呼叫 `google.script.run.submitInvoice(...)`。這個修正無法用 curl 測試驗證（`google.script.run` 是瀏覽器端 JS 機制，不是單純 HTTP 端點），需要使用者實際在瀏覽器裡重新部署新版本後親自測試。
- 2026-12-13：使用者分享了實驗室實際在用的報帳試算表截圖，發現那張表（分頁名稱「發票登記&代墊報帳紀錄」）跟我們目前同步的「發票紀錄」完全是兩回事：那是一張已經有 292+ 列真實資料、有打勾框與多個色塊下拉選單（代墊人、項目類型、用於項目、預計報帳項目）的人工維護表，不是單純的 CSV 鏡像。因此把同步目標直接改成這張真實的表，並且**把原本「整表清空重寫」的同步方式整個拿掉**，改成「只附加新資料」：
  - 同步目標改成 `發票登記&代墊報帳紀錄`，`Code.gs` 的 `handleAppendSync`（原 `handleCsvSync`）改用 `appendRow` 逐列附加，不再 `clearContents()`；找不到這張工作表會回傳錯誤，不會自動建立（避免名稱打錯時默默建出一張無關的表）。
  - 因為這張表沒有發票號碼欄位，且使用者決定**整個系統不再記錄發票號碼**這個欄位：拿掉 `Invoice` 結構的 `invoiceNumber`、CSV 表頭改成「日期,品項,金額」三欄、CLI 新增發票時不再問發票號碼、既有 `data/invoices.csv` 也把舊資料的這欄去掉；公開表單（`doGet`/`submitInvoice`/「表單提交」工作表）也一併拿掉這個欄位，維持系統內一致。
  - 因為目標表是人工在用、不能整表清空重寫，改成「附加新資料」後需要有辦法判斷「這筆是不是已經同步過」：採用使用者選定的方案——在本機存一個 `data/.sync_state`（純文字，一個整數，記錄目前已經同步到 CSV 第幾筆資料列），`sync_main.cpp` 每次只送出這個數字之後的新資料列，送出成功才更新這個數字；完全不依賴試算表裡任何欄位（例如發票號碼）去比對是否重複，也因此拿掉發票號碼不影響去重複邏輯。CSV 被手動刪減到比已同步筆數還少的邊界情況，保守處理成視為「全部都還沒同步過」重新送一次，避免漏同步。
  - 欄位對應：品項/發票日期/價格直接來自 CSV；登記日期自動填同步當天日期；代墊人是否收款預設不打勾（因為新加的這筆顯然還沒核銷）；代墊人、項目類型、用於項目、預計報帳項目、備註都留白，由人工之後在試算表上用下拉選單補——這是因為下拉選單的可選清單是這個實驗室自己的分類（例如 Eurobot/新生教學/ASME/TDK 等好幾種，且不同欄位會隨時間增加新選項），C++ 端沒有能力也不該去猜這些值。
  - 已經用本機假的 HTTP 伺服器（不是真的 Google 試算表）驗證過新的 `sync_main.cpp` 邏輯：第一次同步正確只送出尚未同步過的那幾列、送出成功後正確寫入 `.sync_state`；第二次同步在沒有新資料時正確完全不發送請求。
  - 使用者部署新版 `Code.gs` 後第一次測試仍然 `{"status":"error","unauthorized"}`，而且使用者說「部署過了」。排查發現本機 `config/sync_config.txt` 乾淨無誤（用 `od -c` 確認無隱藏字元），但直接對 `WEBAPP_URL` 下 curl GET，回傳的表單 HTML 裡還看得到「發票號碼」欄位——代表那個網址實際執行的仍是舊版程式碼。原因是使用者部署時點的是「**新增部署作業**」而不是「**管理部署作業→編輯既有部署→版本選新版本**」，新增部署作業會產生一個全新的網址，不會更新 `config/sync_config.txt` 裡原本那個網址在跑的程式碼。這是繼之前「存檔不會自動更新部署」之後，第二種會讓人誤以為「已經部署新版」但其實舊網址仍在跑舊程式碼的情境，往後都可以用「直接 curl GET 部署網址、檢查回傳內容是不是舊版特徵」來快速診斷是不是部署沒有真的生效。改成編輯既有部署、選新版本後重新測試，`./bin/sync_to_sheets` 成功回應 `{"status":"ok","appended":1}`，且 `data/.sync_state` 正確更新為 1，重複執行會正確顯示「沒有新增的發票紀錄，不需要同步」而不會重複附加。至此已對使用者真實的 Google 試算表完整驗證過整個新流程。
  - 不過使用者回報同步成功後在表上找不到那筆「螺絲」資料，搜尋後發現其實被加到第 892 列，而不是預期中緊接在第 293 列附近的最後一筆真實資料下面。原因是 `handleAppendSync` 原本用 `sheet.appendRow()`，它是以「整張表最後一個有任何內容的儲存格」為準，但這張表後面即使看起來是空白列，打勾框儲存格本身其實還是存著 `FALSE` 值（套用打勾框格式不等於真正空白），導致誤判最後一列在很下面。修正成新增 `findLastNonEmptyRow(sheet, col)` 只看「品項」欄（A欄）最後一筆有資料的列當基準，再用 `setValues()` 寫入，不受其他欄位殘留格式值影響。這個修正還沒有重新部署測試，使用者需要再部署一次新版本；而且第 892 列那筆舊資料需要使用者自己手動刪掉或搬到正確位置（因為 `data/.sync_state` 已經記錄這筆同步過，重新執行同步也不會再送一次）。
- 2026-12-15：使用者部署 `findLastNonEmptyRow` 修正版並自行測試過後，提出日期輸入格式要從 `YYYY-MM-DD`（連字號）改成 `YYYY/MM/DD`（斜線）。修改 `src/main.cpp` 的 `isValidDate` 正規表示式與 `readDate()` 的提示/錯誤訊息；CSV 本身沒有固定格式限制、只是存文字，但既有的 `data/invoices.csv` 資料列也一併把日期從 `2026-12-02` 改成 `2026/12/02` 格式以維持一致（因為這個欄位會原封不動透過 `sync_main.cpp` 傳到 Apps Script 寫進試算表的「發票日期」欄，格式不一致看起來會很奇怪）。`src/sync_main.cpp` 跟 `appsscript/Code.gs` 都不需要改，因為同步工具本來就不解析日期內容、只是把 CSV 欄位原封不動轉送。已重新編譯 `bin/expense_tracker` 並用 CLI 手動測試新增一筆 `2026/12/11` 的紀錄、確認輸入驗證與查看紀錄功能都正常，測試用的假資料之後有從 CSV 移除。
- 2026-12-16：把 C++ 端從程序式風格重構成 class 版本，**不改變任何程式功能**。原本只有三個檔案（`Invoice.hpp` 放資料結構與自由函式、`main.cpp`、`sync_main.cpp` 各自把所有邏輯寫在 `main()` 裡），拆成多個類別各自一組 `.hpp`/`.cpp`：`CsvCodec`（CSV 逃脫/解析、金額格式化的靜態方法）、`Invoice`（一筆發票紀錄，唯讀 getter + `toCsvLine()`）、`InvoiceCsvFile`（管理 `data/invoices.csv` 的存在性確保/附加/讀列，這個類別被 CLI 的查看功能與同步工具的讀列功能共用，消除原本兩邊各自重複一份「跳過表頭讀 CSV」邏輯）、`ExpenseTrackerApp`（CLI 選單與輸入驗證，`main.cpp` 現在只是建立它並呼叫 `run()`）、`SyncConfig`（讀設定檔）、`SyncStateStore`（讀寫 `.sync_state`）、`HttpClient`（包裝 libcurl，建構子/解構子負責 `curl_global_init`/`cleanup`，`fetchClean()` 的轉址處理邏輯原封不動保留在 `postJson()` 內）、`InvoiceSyncer`（同步流程的協調者，`sync_main.cpp` 只建立它並呼叫 `run()`）。所有使用者可見的文字（選單、提示、錯誤訊息）、CSV 格式、同步去重複邏輯、`fetchClean`/`findLastNonEmptyRow` 相關的 HTTP 轉址處理都逐行比對保留，沒有新增或拿掉任何功能。`Makefile` 改成多個 `.cpp` 一起編譯進兩個執行檔，並新增 `make linux`（`make` 預設等同 `make linux`，往後編譯指令統一用 `make linux`）；`README.md` 的目錄結構與編譯指令章節同步更新，cron 定時同步章節（第 5 節）與分享表單章節（第 6 節）原封不動保留。`appsscript/Code.gs` 也順便把 `SECRET_TOKEN` 的值從一個已經寫死在檔案裡的真實密鑰，換成純提示文字（「請改成你自己設定的密鑰」），避免版控裡留著真的密鑰——這個真實密鑰先前已經隨 commit `671a085` 推上公開 GitHub remote（`Allen9534612/Computer-Programming-Final-Project`），日後建議重新產生一組新密鑰並重新部署，但這次沒有去改寫 git 歷史。沒有動到 `data/` 或 `config/sync_config.txt`。已在暫存資料夾（非專案目錄、非真實試算表）用 `make linux` 編譯並手動測試：新增紀錄（含品項含逗號需要 CSV 引號逃脫的情況）、查看紀錄、離開選單、空白品項/錯誤日期格式/非正數金額的重新輸入提示、尚無紀錄時的提示訊息，結果都與重構前一致。
- 2026-12-16：把前一則提到的 16 個類別檔案（`CsvCodec`、`Invoice`、`InvoiceCsvFile`、`ExpenseTrackerApp`、`SyncConfig`、`SyncStateStore`、`HttpClient`、`InvoiceSyncer` 各自的 `.hpp`/`.cpp`）從 `src/` 搬到新建的 `lib/`，`src/` 現在只留 `main.cpp`、`sync_main.cpp` 這兩個入口檔（各自建立對應類別並呼叫 `run()`）。沒有發現任何「沒包成 class 且已經不需要」的舊程式可以移除——上一輪重構時三個舊檔（`Invoice.hpp`/`main.cpp`/`sync_main.cpp`）已經直接改寫成現在的樣子，沒有留下孤兒檔案。`Makefile` 的 `MAIN_SRCS`/`SYNC_SRCS` 改成指到 `lib/`，並加上 `CXXFLAGS += -Ilib`，讓 `src/main.cpp` 裡 `#include "ExpenseTrackerApp.hpp"` 這種不帶路徑的寫法能透過 include path 找到 `lib/` 下的標頭，不用把所有 include 都改成相對路徑。`README.md` 目錄結構區塊同步改成 `src/`（兩個入口）＋`lib/`（其餘類別）的對照。已重新 `make clean && make linux` 編譯成功（無警告），並在暫存資料夾重新測試新增（含逗號品項）、查看、離開，行為與搬移前一致。
- 2026-12-16：新增「墊付人」欄位。使用者提出應該要記錄墊付人，討論後確認用自由輸入文字（CLI 問什麼就存什麼，不檢查跟試算表「代墊人」下拉選單既有選項是否一致），且 CLI 問答順序改成「品項→墊付人→日期→金額」、CSV 欄位順序也對應改成「品項,墊付人,日期,金額」（原本是「日期,品項,金額」）。這跟先前「代墊人留白、由人工用下拉選單補」的決定是刻意的改變，不是忘記那個理由——使用者現在就是要讓 C++ 端寫入這欄，下拉選單的資料驗證在值不符合選項時只會顯示警告小三角，不會擋下寫入。修改 `lib/Invoice.hpp/.cpp`（新增 `payer` 欄位與對應建構子/getter，`toCsvLine()` 輸出順序改成 item,payer,date,amount）、`lib/InvoiceCsvFile.cpp`（`kHeader` 改成「品項,墊付人,日期,金額」）、`lib/ExpenseTrackerApp.cpp`（`addInvoiceFlow` 新增 `readNonEmpty("墊付人：")` 問答、`viewInvoicesFlow` 的欄位數量檢查從 `< 3` 改成 `< 4` 並照新順序顯示）。`lib/InvoiceSyncer.cpp` 本身不用改，因為它是逐列把任意數量的 CSV 欄位原封不動包進 JSON 送出，不關心欄位語意。`appsscript/Code.gs` 的 `handleAppendSync` 改成從 `r[0]/r[1]/r[2]/r[3]` 讀出 item/payer/date/amount（原本是 `r[0]/r[1]/r[2]` 讀 date/item/amount），寫入試算表時把原本填空字串的「代墊人」欄改填這個 payer 值。`README.md` 的欄位對應表加上「代墊人」那一列並更新同步訊息裡的欄位順序敘述，順便修正了一處早就過時、還寫著已經拿掉的「發票號碼」欄位的介紹句。因為 `data/invoices.csv` 目前只有表頭、沒有真正的舊資料列，這次欄位重新排序不需要處理既有資料的相容性問題。已重新 `make clean && make linux` 編譯成功（無警告），並在暫存資料夾測試新增（含逗號品項、含逗號墊付人皆能正確 CSV 逃脫）、墊付人留空時會被擋下重新輸入、查看紀錄會依新順序正確顯示四個欄位；沒有連線到真實試算表測試 `Code.gs` 的改動，使用者需要自行部署新版本後測試。
