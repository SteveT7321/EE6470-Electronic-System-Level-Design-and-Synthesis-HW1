# 2023 EE6470 HW1 — Median and Mean Filter with SystemC FIFO channels

Part 1 `mmfilter_FIFO`：用 FIFO channel 實作 median + mean filter，每個輸出像素都重新傳送整個視窗。
Part 2 `mmfilter_FIFO_databuffer`：在 filter 裡加 data buffer，同一列中只傳送新進來的那一行像素。

## 演算法

對每個顏色通道（R、G、B）分別做：

1. **Median filter**：每個像素取自身與 8 個鄰居（3×3）的中位數。
2. **Mean filter**：再對 median 結果做 3×3 加權平均，mask = `[[1,1,1],[1,2,1],[1,1,1]]`，總和除以 10。

影像外的像素一律補 0。因為 mean 需要 3×3 個 median，而每個 median 又需要 3×3 個像素，**一個輸出像素依賴 5×5 的輸入視窗**。

> 修正說明：舊版程式把「同一個 median 值」乘上 9 個權重再除以 10，結果永遠等於 median 本身，mean filter 實際上沒有作用；data buffer 版還有索引錯誤（`flattened_r[k++]` 一次跳三格），兩個版本輸出不一致。本版改成正確的「先 median、再對 3×3 個 median 做 mean」，兩個版本輸出完全相同。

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
