import numpy as np
import matplotlib.pyplot as plt

# ---------- 数据 ----------
X       = np.array([10,20,30,40,50,60,70,80,90,100])
line_y  = np.array([100.871,158.121, 178.803, 192.538, 263.162, 223.224,296.511,291.172,303.211,331.762])
# 超过 2000 的 3471.610 不再画出，直接按"没跑出来"打叉
line_y2 = np.array([142.816,270.084, 426.556, 575.100, 714.173, 968.810, 1440.035,np.nan,np.nan,np.nan])
# candidates (ss_col80row, 100k -> 1M)
bar_h   = np.array([1289125,1197362,1199971,1165897,1156549,1150399,1141641,1187992,1156617,1144247])

THRESHOLD = 2000          # 时限

# ---------- 画图 ----------
fig, ax1 = plt.subplots(figsize=(4.5,2.5))

# 折线
ax1.plot(X, line_y, 'o-', color='#1f77b4', lw=1.8)
ax1.plot(X, line_y2, 'o-', color='#e67e22', lw=1.8)

CEILING = THRESHOLD * 1.18

# 红叉：所有没跑出来的点，直接打在顶部
miss = np.isnan(line_y2)
ax1.scatter(X[miss], [CEILING*0.96]*miss.sum(),
            marker='x', s=100, color='red', zorder=5)

ax1.set_ylim(1, CEILING)

# 阈值参考线
ax1.axhline(THRESHOLD, ls='--', lw=1, color='gray', alpha=0.7)

# 坐标轴
ax1.set_ylabel('Running time (s)')
ax1.set_xlabel('tpcds_3_Col80(Rows[%])', fontweight='bold')

# 柱状（candidates，单柱）
ax2 = ax1.twinx()
ax2.bar(X, bar_h, width=2.2, alpha=0.35, color='#3a9a6d')
ax2.set_ylabel('Candidates (#)')
ax2.set_ylim(0, max(bar_h)*1.1)

plt.tight_layout()
plt.savefig('row_sca_col80_cand.png', dpi=150)
try:
    plt.savefig('row_sca_col80_cand.pdf')
    print('saved png + pdf')
except PermissionError:
    print('saved png; pdf 被占用，请关闭后重跑')
