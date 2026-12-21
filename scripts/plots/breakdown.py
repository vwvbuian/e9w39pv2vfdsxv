
import matplotlib.pyplot as plt
import numpy as np

# 数据
datasets = ['adult', 'diabetic_30c','atom', 'fd-reduced-30','struct-sheet','spots','ncvoter','store_sales','tpcds_1','tpcds_2','tpcds_3','ditag_feature']
# 数据：r12 (14/13, Start-Process 干净) 11 数据集 + tpcds_3 用 sig14(与 run12_final 1242.86 一致)
# sampler = 我们的 sampler+enumerator；inductor = hitting_sets；auditor；refiner
# 单位：秒
sampler = [0.13020, 11.78821, 0.15777, 0.17355, 0.33419, 0.23455, 0.33482, 0.31854, 0.59472, 12.87717, 165.285, 0.35851]
auditor = [0.256085, 25.16443, 0.48068, 0.000240, 0.20282, 0.00092, 0.93173, 0.000940, 47.5815, 11.57905, 787.848, 1.37004]
refiner = [0.001353, 0.111747, 0.000871, 0.000222, 0.000416, 0.000012, 0.000087, 0.000136, 2.93955, 0.014010, 289.891, 0.000115]
inductor = [0.000817, 0.023883, 0.000301, 0.000063, 0.000103, 0.000010, 0.000023, 0.000032, 0.007060, 0.010147, 0.189647, 0.000031]

# 计算百分比
totals = np.array(sampler) + np.array(auditor) + np.array(refiner) + np.array(inductor)
sampler_pct = np.array(sampler) / totals * 100
auditor_pct = np.array(auditor) / totals * 100
refiner_pct = np.array(refiner) / totals * 100
inductor_pct = np.array(inductor) / totals * 100

# 配色
colors = ['#E8927C', '#6BAED6', '#74C476', '#9E9AC8']
labels = ['Hypergraph Sampler', 'Rejection Auditor', 'Non-AFD Refiner', 'Logical Inductor']

fig, ax = plt.subplots(figsize=(8.5, 3))

x = np.arange(len(datasets))
width = 0.7

# 百分比堆叠
ax.bar(x, sampler_pct, width, color=colors[0], edgecolor='white', linewidth=0.5)
ax.bar(x, auditor_pct, width, bottom=sampler_pct, color=colors[1], edgecolor='white', linewidth=0.5)
ax.bar(x, refiner_pct, width, bottom=sampler_pct+auditor_pct, color=colors[2], edgecolor='white', linewidth=0.5)
ax.bar(x, inductor_pct, width, bottom=sampler_pct+auditor_pct+refiner_pct, color=colors[3], edgecolor='white', linewidth=0.5)

# 在柱子上标注总时间（秒）
#for i, total in enumerate(totals):
#   ax.text(x[i], 103, f'{total:.1f}s', ha='center', va='bottom', fontsize=9, fontweight='bold', color='#333333')

#在段内标注百分比（如果占比 > 8% 才标，避免拥挤）
def label_segments(x_pos, segments, bottoms, values):
    for i in range(len(x_pos)):
        for j, (seg, bot, val) in enumerate(zip(segments, bottoms, values)):
            h = seg[i]
            if h > 10:
                y = bot[i] + h/2
                ax.text(x_pos[i], y, f'{h:.1f}%', ha='center', va='center', fontsize=8, color='white', fontweight='bold')

bottoms = [np.zeros_like(sampler_pct), sampler_pct, sampler_pct+auditor_pct, sampler_pct+auditor_pct+refiner_pct]
segments = [sampler_pct, auditor_pct, refiner_pct, inductor_pct]
values = [sampler, auditor, refiner, inductor]

label_segments(x, segments, bottoms, values)

ax.set_xlabel('Dataset', fontsize=11,fontweight="bold", color='black')
ax.set_ylabel('Runtime (%)', fontsize=11, color='black')
ax.set_xticks(x)
ax.set_xticklabels(datasets, fontsize=9,rotation=-35)
ax.set_ylim(0, 110)
ax.yaxis.grid(True, linestyle='--', alpha=0.3, color='#999999')
ax.set_axisbelow(True)
ax.spines['top'].set_visible(False)
#ax.tick_params(colors='#555555')

plt.tight_layout()
plt.savefig('./runtime_analysis.pdf', dpi=300, bbox_inches='tight')
plt.show()