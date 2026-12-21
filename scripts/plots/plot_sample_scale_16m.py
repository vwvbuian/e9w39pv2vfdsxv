import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D

labels = ["100k", "1M", "2M", "4M", "8M", "16M"]
x = np.arange(6)

# time (wall) 与 to_validate
# 16M 采样数据已补齐（tpcds_3 wall=1999.8, to_validate=2778）
t3 = [6220.0, 1709.5, 1318.9, 1243.9, 1530.0, 1999.8]
v3 = [8012, 5035, 4393, 3910, 3329, 2778]
t1 = [659.5, 297, 67.6, 63.6, 56.8, 51]
v1 = [785, 551, 446, 376, 320, 246]
t2 = [130.0, 47.8, 42.8, 43.5, 40.3, 41.1]
v2 = [422, 208, 184, 150, 117, 92]

c3, c1, c2 = '#2E5EAA', '#D1495B', '#3C9D6E'
fig, ax1 = plt.subplots(figsize=(5, 3))

# 折线本身不带 marker
ax1.plot(x, t3, '-', color=c3, lw=1.8, label='tpcds_3 time')
ax1.plot(x, t1, '-', color=c1, lw=1.8, label='tpcds_1 time')
ax1.plot(x, t2, '-', color=c2, lw=1.8, label='tpcds_2 time')

# 自适应最近点: tpcds_3(2M), tpcds_1(2M), tpcds_2(8M)
near = [(t3, 2, c3), (t1, 2, c1), (t2, 4, c2)]
for arr, xp, col in near:
    # 其余点保持实心圆
    solid = [i for i in range(len(x)) if i != xp]
    ax1.plot([x[i] for i in solid], [arr[i] for i in solid],
             'o', color=col, markersize=6)
    # 原本三角形标注的位置画空心圆（无填充）
    ax1.plot(x[xp], arr[xp], 'o', markersize=7,
             markerfacecolor='none', markeredgecolor='black', markeredgewidth=1.2)

ax1.set_ylabel('Wall-clock time (s)', fontsize=9)
ax1.set_xlabel('Sample size (pairs)', fontsize=11, fontweight='bold')
ax1.set_xticks(x); ax1.set_xticklabels(labels, fontsize=8)
# 突出 100k 刻度标签（加粗）
for _lbl in ax1.get_xticklabels():
    if _lbl.get_text() == '100k':
        _lbl.set_fontweight('bold')
        _lbl.set_fontsize(9)
ax1.set_yscale('log')
ax1.set_ylim(10, 10000)
ax1.grid(False)

# 柱: to_validate (同色)
ax2 = ax1.twinx()
w = 0.25
ax2.bar(x - w, v3, w, alpha=0.40, color=c3, label='tpcds_3 #validated')
ax2.bar(x,     v1, w, alpha=0.40, color=c1, label='tpcds_1 #validated')
ax2.bar(x + w, v2, w, alpha=0.40, color=c2, label='tpcds_2 #validated')
ax2.set_ylabel('Validated (#)', fontsize=9)
ax2.set_yscale('log')
ax2.set_ylim(50, 12000)
# 让 ax1(线+三角) 画在 ax2(柱) 之上, 背景透明
ax1.set_zorder(ax2.get_zorder() + 1)
ax1.patch.set_visible(False)

plt.tight_layout()
OUT = "./new_sample_scale"
plt.show()
plt.savefig(OUT + '.pdf', bbox_inches='tight', dpi=300)
plt.savefig(OUT + '.png', bbox_inches='tight', dpi=200)
print("saved", OUT)
