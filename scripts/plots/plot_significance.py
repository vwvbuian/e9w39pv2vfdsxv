import numpy as np
import matplotlib.pyplot as plt

confidence = np.array([80, 85, 90, 95, 99, 99.9,99.99,100])
alpha = 1 - confidence/100
line_y  = np.array([671.1, 796.2, 911.4, 901.5, 1196.9, 1281.9,1557.3,1983.1])

# ---------- 关键修改：提供两类 Dependencies 数据 ----------
# 示例：假设原始 bar_h 被拆分为 "强依赖" 和 "弱依赖"
# 请替换为你真实的两类数据
bar_h_weak = np.array([ 3845,2202,1026,461,115,2,2,0])     
# 计算总量用于Y轴范围
bar_h_total = bar_h_weak

THRESHOLD = 2000
x_manual = np.array([0, 1, 2, 3, 4,5, 6,7])

# ---------- 画图 ----------
fig, ax1 = plt.subplots(figsize=(5, 3))

line1, = ax1.plot(x_manual, line_y,  'o-', color='#1f77b4', lw=1.8, label='Time')

ax1.set_ylabel('Running time (s)')

# 条形图 - 分组条形（核心修改）
ax2 = ax1.twinx()
ax2.grid(False)
ax1.grid(False)
width = 0.5
# 第二类：显眼但不刺眼的珊瑚红
bar2 = ax2.bar(x_manual, bar_h_weak, width=width, alpha=0.35, 
               color='#e74c3c', label='Incomplete count')

ax2.set_ylabel('Incomplete Count')
ax2.set_yscale('log')


ax1.set_xticks(x_manual)
beta_labels = ['0.2000', '0.1500', '0.1000', '0.0500',
               '0.0100', '0.0010', '0.0001', r'0.0000($10^{-12}$)']
ax1.set_xticklabels(beta_labels, rotation=45)
ax1.set_xlabel('Significance level(β)', fontweight='bold',fontsize=11)

lines1, labels1 = ax1.get_legend_handles_labels()
lines2, labels2 = ax2.get_legend_handles_labels()
ax1.legend(lines1 + lines2, labels1 + labels2, loc='upper right',bbox_to_anchor=(0.8, 1), fontsize=7, 
          frameon=True, fancybox=False, edgecolor='gray')

# ---------- 合并图例 ----------
handles1, labels1 = ax1.get_legend_handles_labels()
handles2, labels2 = ax2.get_legend_handles_labels()
plt.tight_layout()
plt.savefig('new_significance_level.pdf')
plt.show()