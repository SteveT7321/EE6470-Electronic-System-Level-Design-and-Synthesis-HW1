# 2023 EE6470 HW1 — Median and Mean Filter with SystemC FIFO channels

Part 1 `mmfilter_FIFO`：用 FIFO channel 實作 median + mean filter，每個輸出像素都重新傳送整個視窗。
Part 2 `mmfilter_FIFO_databuffer`：在 filter 裡加 data buffer，同一列中只傳送新進來的那一行像素。

## 結果圖

兩個版本（`mmfilter_FIFO`、`mmfilter_FIFO_databuffer`）的輸出完全相同，都與 `reference/mm_reference.py` 逐位元一致（2026-12-06 在 Ubuntu 20.04 重跑）。左：輸入（有椒鹽雜訊）；右：輸出；下排是紅框放大。白點被 median 去掉，mean 讓畫面稍微平滑；邊緣一圈略暗是因為影像外補 0（題目定義，參考模型也一樣）。

![house](images/house.png)
![cameraman](images/cameraman.png)

## 演算法

對每個顏色通道（R、G、B）分別做：

1. **Median filter**：每個像素取自身與 8 個鄰居（3×3）的中位數。
2. **Mean filter**：再對 median 結果做 3×3 加權平均，mask = `[[1,1,1],[1,2,1],[1,1,1]]`，總和除以 10。

影像外的像素一律補 0。因為 mean 需要 3×3 個 median，而每個 median 又需要 3×3 個像素，**一個輸出像素依賴 5×5 的輸入視窗**。

## 2023 年版本的問題與修正

| # | Bug | 影響的版本 | 後果 | 狀態 |
|---|---|---|---|---|
| 1 | Mean filter 沒有作用 | 兩個版本 | 輸出只有 median，少了平滑 | 已修正 |
| 2 | 攤平陣列時 `k++` 一圈加 3 次 | `mmfilter_FIFO_databuffer` | median 用到未初始化的值，並寫出陣列範圍 | 已修正 |

2023 年的兩個版本都能編譯執行，去雜訊（median）的效果也看得出來，所以單看輸出圖不容易發現問題。這次重做時，先寫 Python 參考模型，再拿模型的輸出跟程式逐位元比對，才找出這兩個 bug。下面的「實測」都是把 2023 年的程式碼（commit `44d80f8`）實際編譯執行得到的。

### 1. Mean filter 沒有作用（兩個版本都有）

舊版只讀 3×3 個像素，算出**一個** median，再把這個值乘上 9 個權重、除以 10：

```cpp
unsigned char filtered_r = pixels_r[4];          // 一個 median
for (v...) for (u...)
    sum_r += filtered_r * mask[u][v];            // 9 次都是同一個值
filtered_r = sum_r / 10;                         // = filtered_r × 10 / 10
```

權重總和剛好是 10，所以結果永遠等於 median 本身，整個 filter 只做了 median。正確做法是對**9 個不同位置的 median** 做加權平均。每個 median 又要看自己周圍的 3×3，所以一個輸出像素需要 5×5 的輸入視窗。

實測（`mmfilter_FIFO`，舊版 vs 修正版）：

| 圖 | 舊版輸出 = 純 3×3 median？ | 與修正版不同的 RGB 值 | 平均差 | 最大差 |
|---|---|---|---|---|
| house | 是，完全相同 | 48.4% | 1.19 | 82 |
| cameraman | 是，完全相同 | 61.6% | 1.88 | 81 |

Mean 的效果是再平滑一點，肉眼很難看出來，只看輸出圖不容易發現這個 bug。

### 2. Data buffer 版攤平陣列時索引錯誤

Data buffer 的設計本身是對的：3×3 視窗往右滑一格時，留下右邊兩行共 6 個像素，只讀新的 3 個。問題出在排序前把 3×3 攤平成 9 個值的地方：

```cpp
int k = 0;
for (i...) for (j...) {
    flattened_r[k++] = pixel_r[i][j];
    flattened_g[k++] = pixel_g[i][j];   // 同一圈內 k 又加 1
    flattened_b[k++] = pixel_b[i][j];   // 再加 1
}
```

三個顏色共用一個 `k`，一圈加 3 次：

- R 只寫進 `[0]`、`[3]`、`[6]`，G、B 也各只寫進 3 格。其餘 6 格沒有初始化。
- 第 4 圈起寫到 `[9]`～`[26]`，超出陣列範圍。這是未定義行為。

排序取中位數時，用的是 3 個真值加 6 個不確定的值。應該是三個顏色都寫入 `[k]`，一圈結束才 `k++`。

實測：舊的 data buffer 版與舊的 FIFO 版輸出應該相同，實際上 house 有 49.8% 的值不同（最大差 203），cameraman 有 57.9% 不同（最大差 189）。

### 修正後

- **Bug 1：** 兩個版本都改成先算 5×5 視窗內 9 個不同位置的 median，再取加權平均（`filter_def.h` 的 `median3x3`、`mean3x3`）。
- **Bug 2：** 三個顏色寫入同一個位置 `[k]`，一圈結束才 `k++`。
- **Data buffer 跟著擴大：** 保留 5×5 視窗中可重用的 20 個像素，以及 3×3 median 中可重用的 6 個；每次只讀 5 個新像素、重算 3 個 median。

驗證：兩個版本、兩張圖的輸出都與參考模型逐位元相同。Windows 10（SystemC 2.3.4、MinGW GCC）和 Ubuntu 20.04（SystemC 2.3.3、GCC 9）上都實跑過。

## 架構

| | 每個輸出像素傳送的像素數 | Filter 內的 buffer |
|---|---|---|
| `mmfilter_FIFO` | 25（整個 5×5 視窗） | 無 |
| `mmfilter_FIFO_databuffer` | 每列第一個像素 25；其餘 5（最右邊新的一行） | 5×5 像素視窗中可重用的 20 個像素，加上 3×3 median 中可重用的 6 個 |

Data buffer 版用 `i_buffer` FIFO 告訴 filter 這次是「整個新視窗」還是「只有新的一行」。視窗右移一格時，filter 把 buffer 左移一行，只讀入 5 個新像素，也只重算新的那一行 3 個 median。

## 執行

```
$ cd mmfilter_FIFO          # 或 mmfilter_FIFO_databuffer
$ mkdir build && cd build
$ cmake ..
$ make
$ make run                  # 產生 house_noise_out.bmp、cameraman_noise_out.bmp
$ make check                # 和 golden/ 比對
```

## 驗證

`reference/mm_reference.py` 是獨立的 numpy 參考模型（另外用逐像素暴力迴圈交叉驗證過），`golden/` 由它產生：

```
$ python reference/mm_reference.py check mmfilter_FIFO/house_noise.bmp build/house_noise_out.bmp
PASS: ... matches the reference (786432 bytes)
```

兩個版本、兩張圖（house、cameraman，512×512）的輸出都與參考模型逐位元相同。

## 結果

時脈週期 1 ns，影像 512×512（實跑：SystemC 2.3.4）：

| 版本 | 傳送像素總數 | Simulation time |
|---|---|---|
| `mmfilter_FIFO` | 512 × 512 × 25 = 6,553,600 | 6,553,600 ns |
| `mmfilter_FIFO_databuffer` | 512 × (25 + 511 × 5) = 1,320,960 | 1,320,960 ns |

Testbench 每傳一個像素等 1 個 cycle，filter 的 5 cycle 運算延遲和下一個像素的傳送重疊，所以 simulation time 等於傳送的像素數。

## 結論

用 data buffer 重用同一列中重疊的視窗後，傳輸量減為約 1/5，simulation time 從 6,553,600 ns 降到 1,320,960 ns（約 4.96 倍）。代價是 filter 需要多存 20 個像素與 6 個 median（每個通道），實際硬體設計還要一起評估面積、功耗與時序。
