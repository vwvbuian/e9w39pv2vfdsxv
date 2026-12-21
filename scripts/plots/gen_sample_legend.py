import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D
from matplotlib.patches import Patch

c3, c1, c2 = '#2E5EAA', '#D1495B', '#3C9D6E'

# ncol=3 是"按列填充"，因此按列重排 handles：
#   列0 = [time_3, validated_3, ▲]  列1 = [time_1, validated_1]  列2 = [time_2, validated_2]
# 显示出来就是：第一行 3 time / 第二行 3 validated / 第三行 ▲
handles = [
    Line2D([], [], color=c3, marker='o', lw=1.8, label='tpcds_3 time'),
    Patch(facecolor=c3, alpha=0.4, label='tpcds_3 #validated'),
    Line2D([], [], marker='o', markerfacecolor='none', markeredgecolor='black',
           linestyle='None', markersize=8, label='closest to adaptive sampling'),
    Line2D([], [], color=c1, marker='o', lw=1.8, label='tpcds_1 time'),
    Patch(facecolor=c1, alpha=0.4, label='tpcds_1 #validated'),
    Line2D([], [], color=c2, marker='o', lw=1.8, label='tpcds_2 time'),
    Patch(facecolor=c2, alpha=0.4, label='tpcds_2 #validated'),
]

fig = plt.figure(figsize=(7.5, 2.0))
fig.legend(handles=handles, loc='center', ncol=3, fontsize=14, frameon=False)
fig.savefig('sample_scale7_legend.pdf', bbox_inches='tight', dpi=300)
fig.savefig('sample_scale7_legend.png', bbox_inches='tight', dpi=200)
print('saved sample_scale7_legend.pdf / .png')
