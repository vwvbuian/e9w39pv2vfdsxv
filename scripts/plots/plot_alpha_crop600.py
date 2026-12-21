import numpy as np
import matplotlib.pyplot as plt

# ---------- 数据（diabetic_30c, 30列 x 101766行, Hyper-AFD 14/13 vs Pyro）----------
alpha_vals = np.array([0.001, 0.003, 0.005, 0.01, 0.03, 0.05, 0.1])
x = np.arange(len(alpha_vals))

# 运行时间（wall clock, 秒）
runtime_ours = np.array([370.09, 101.1, 76.28, 39.06, 20.96, 16.51, 14.38])
runtime_pyro = np.array([1625.2, 381.0, 256.8, 123.0, 39.7, 22.0, 8.8])

# 漏报数（incomplete，#）
missed_ours = np.array([26, 8.4, 6, 0, 0, 0, 0])
missed_pyro = np.array([25642, 3202, 3228, 1086, 16, 45, 17])

CEILING = 600  # 时间轴裁剪上限：不迁就 pyro 的 1625.2s 点，单独标注

# ---------- 画图 ----------
fig, ax1 = plt.subplots(figsize=(5, 2.7))

# 折线（时间）
ax1.plot(x, runtime_ours, 'o-', color='#1f77b4', lw=1.8, label='Hyper-AFD time')
ax1.plot(x, runtime_pyro, 'o-', color='#e67e22', lw=1.8, label='Pyro time')

#ax1.set_ylim(0, CEILING)          # 裁剪到 600s
ax1.set_ylabel('Running time (s)', fontsize=9)
ax1.set_xlabel(r'Error threshold ($\alpha$)', fontsize=11, fontweight='bold')
ax1.set_xticks(x)
ax1.set_xticklabels([str(a) for a in alpha_vals], fontsize=8)

# # 标注被裁剪掉的 pyro 0.001 点（真实值 1625.2s）
# ax1.annotate('1625.2 s',
#              xy=(x[0], CEILING),                    # 箭头指向裁剪边缘
#              xytext=(x[0] + 0.55, CEILING * 0.90),  # 文字位置
#              fontsize=9, fontweight='bold', color='black', va='center',
#              arrowprops=dict(arrowstyle='->', color='black', lw=1.2))

# ---------- 右轴：并排柱状图（incomplete，log 轴）----------
ax2 = ax1.twinx()
width = 0.35
bars_ours = ax2.bar(x - width / 2, missed_ours, width, alpha=0.5, color='#1f77b4',
                    label='Hyper-AFD (#Incomplete)')
bars_pyro = ax2.bar(x + width / 2, missed_pyro, width, alpha=0.5, color='#e67e22',
                    label='Pyro (#Incomplete)')

ax2.set_ylabel('Incomplete Count (#)', fontsize=9)
ax2.set_yscale('log')
ax2.set_ylim(bottom=1)   # log 轴：0 值的柱子不显示

# 合并图例
lines1, labels1 = ax1.get_legend_handles_labels()
lines2, labels2 = ax2.get_legend_handles_labels()
ax1.legend(lines1 + lines2, labels1 + labels2, loc='upper right', fontsize=7,
           frameon=True, fancybox=False, edgecolor='gray')

plt.tight_layout()
plt.savefig('alpha_trans_crop600.pdf', bbox_inches='tight', dpi=300)
plt.savefig('alpha_trans_crop600.png', bbox_inches='tight', dpi=300)
plt.show()
