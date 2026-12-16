# 報帳系統

用 C++ 輸入發票資料（品項、墊付人、日期、金額）並存成 CSV，再用另一個 C++ 小工具把 CSV 同步到 Google 試算表（透過 Google Apps Script Web App，不需要 Python、不需要帳密登入）。

## 目錄結構

```
src/main.cpp               主程式入口：建立 ExpenseTrackerApp 並執行
src/sync_main.cpp          同步工具入口：建立 InvoiceSyncer 並執行
lib/ExpenseTrackerApp.*    CLI 選單類別：新增發票、查看紀錄、輸入驗證
lib/InvoiceSyncer.*        同步流程類別：組 JSON payload、呼叫 HttpClient、更新同步狀態
lib/SyncConfig.*           讀取 config/sync_config.txt（WEBAPP_URL、TOKEN）
lib/SyncStateStore.*       讀寫 data/.sync_state（已同步到第幾筆資料列）
lib/HttpClient.*           包裝 libcurl 的 HTTP POST/GET（Linux 版）
lib/HttpClient_win.cpp     包裝 WinHTTP 的 HTTP POST/GET（Windows 交叉編譯版，共用 HttpClient.hpp）
lib/InvoiceCsvFile.*       管理 data/invoices.csv：確保檔案存在、附加、讀出資料列
lib/Invoice.*              一筆發票紀錄（品項、墊付人、日期、金額）與 CSV 序列化
lib/CsvCodec.*             CSV 欄位逃脫/解析、金額格式化
lib/Console.*              終端機輸入輸出：讀取並驗證使用者輸入，Windows 上另外接管 std::cout/std::cerr 以正確顯示中文
appsscript/Code.gs         要貼到 Google 試算表 Apps Script 編輯器的程式碼
config/                    同步設定（實際的 sync_config.txt 不會進版控）
data/invoices.csv          產生出來的發票紀錄（執行後才會出現，不會進版控）
data/.sync_state           本機記錄已同步到試算表的筆數（不會進版控）
```

## 1. 編譯

```bash
make linux
```

會產生兩個執行檔：`bin/expense_tracker`（主程式）與 `bin/sync_to_sheets`（同步工具）。

同步工具需要 libcurl 開發套件，若編譯失敗請先安裝：

```bash
sudo apt install libcurl4-openssl-dev   # Debian/Ubuntu
```

### 交叉編譯 Windows 版（可選）

在 Linux 上先裝好 mingw-w64：

```bash
sudo apt install g++-mingw-w64-x86-64
```

然後執行：

```bash
make windows
```

會產生 `bin/windows/expense_tracker.exe` 與 `bin/windows/sync_to_sheets.exe`，兩個都加了 `-static` 系列旗標靜態連結，複製到 Windows 機器上可以直接雙擊執行，不需要額外安裝任何執行環境（也不需要 libcurl，Windows 版的同步工具改用作業系統內建的 WinHTTP）。這兩個 `.exe` 只在這台 Linux 機器上編譯、驗證過可以成功產生，實際在 Windows 上執行的行為（尤其是 `sync_to_sheets.exe` 連線 Google 試算表那段）還沒有實機測試過，請自行驗證。

## 2. 輸入發票紀錄

```bash
./bin/expense_tracker
```

選單可以新增發票紀錄或查看目前所有紀錄，每次新增都會附加一列到 `data/invoices.csv`。

## 3. 設定 Google 試算表同步（一次性設定，之後不需要再登入）

1. 打開你要用的 Google 試算表 → 「擴充功能」→「Apps Script」。
2. 把 `appsscript/Code.gs` 的內容整個貼進去，取代預設的程式碼。
3. 把程式碼裡的 `SECRET_TOKEN` 改成你自己想的一串密鑰（不要用範例裡的字串）。
4. 點右上角「部署」→「新增部署作業」：
   - 類型選「網頁應用程式」
   - 執行身分：「我」
   - 具有存取權的使用者：「任何人」
   - 按「部署」，會拿到一個網址，結尾是 `/exec`，把它複製下來。
5. 回到這個專案，複製設定檔範本：
   ```bash
   cp config/sync_config.example.txt config/sync_config.txt
   ```
6. 編輯 `config/sync_config.txt`，填入剛剛拿到的網址與你在 `Code.gs` 設的密鑰：
   ```
   WEBAPP_URL=https://script.google.com/macros/s/xxxxx/exec
   TOKEN=你自己設定的密鑰
   ```

## 4. 執行同步

```bash
./bin/sync_to_sheets
```

只會把「上次同步之後新增」的發票紀錄，附加到試算表裡 `發票登記&代墊報帳紀錄` 這個分頁的最後面（品項、墊付人、日期、金額），不會動到既有資料、打勾框或其他人填的欄位，重複執行也不會重複附加同一筆。這張分頁必須已經存在於試算表裡（不會自動建立），欄位對應如下，其餘欄位留白由人工之後補：

| 試算表欄位 | 來源 |
|---|---|
| 品項 | CSV |
| 代墊人 | CSV（CLI 自由輸入文字，不保證跟這欄下拉選單既有選項完全一致，不一致只會顯示驗證警告小三角、不影響寫入） |
| 發票日期 | CSV |
| 登記日期 | 同步當天日期（自動填） |
| 代墊人是否收款 | 預設不勾選 |
| 價格 | CSV |

已經同步過的筆數記錄在本機的 `data/.sync_state`（不進版控），如果想強制重新同步全部紀錄，刪除這個檔案即可。

## 5. 設定定期自動同步（選用）

同步工具本身不會自動定時執行，可以用 cron 排程，例如每小時同步一次：

```bash
crontab -e
```

加入一行（路徑請換成實際專案路徑）：

```
0 * * * * cd /home/allen16542/Desktop/Final_Project && ./bin/sync_to_sheets >> sync.log 2>&1
```

## 6. 分享一個表單給別人填寫

同一個部署網址（`config/sync_config.txt` 裡的 `WEBAPP_URL`）除了給 C++ 同步工具用，直接在瀏覽器打開也會看到一個報帳表單，可以直接把這個網址分享給別人：

1. 把 `WEBAPP_URL` 那串網址（`.../exec`）複製給對方，對方不需要登入、不需要裝任何東西，用瀏覽器打開就能看到表單。
2. 對方填寫「姓名、日期、品項、金額、發票號碼」後按送出，資料會寫進 Google 試算表的「**表單提交**」工作表（跟 C++ 同步用的「發票紀錄」工作表是分開的，不會互相覆蓋或清空）。
3. 要查看別人提交的紀錄，直接打開 Google 試算表看「表單提交」那個分頁即可。

> 因為部署設定是「任何人」都能存取，等於知道這個網址的人都能提交資料，請只把網址分享給你信任的人。若改了 `appsscript/Code.gs` 的內容，記得照第 3 步「部署新版本」的方式重新部署，不然看到的還是舊版表單。
