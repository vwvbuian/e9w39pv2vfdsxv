import matplotlib.pyplot as plt

# 数据（实际测得的峰值 RSS，单位 MB）
datasets = ['diabetic_30c', 'ditag_feature', 'tpcds_1', 'store_sales']
ours = [3385, 785, 1853, 377]
pyro = [8141, 1935, 17737, 676]

# 简单柱状图
plt.figure(figsize=(5, 2.5))
x = range(len(datasets))
plt.bar(x, ours, width=0.4, label='Hyper-AFD', color='#1f77b4', align='center')
plt.bar([i + 0.4 for i in x], pyro, width=0.4, label='Pyro', color='#e67e22', align='center')

plt.xticks([i + 0.2 for i in x], datasets)
plt.ylabel('Memory (MB)')
plt.xlabel("Dataset",fontweight='bold',fontsize=11)
plt.legend()

plt.tight_layout()
plt.savefig("memory.png", bbox_inches='tight', dpi=200)
try:
    plt.savefig("new_memory.pdf", bbox_inches='tight')
except PermissionError:
    print("pdf 被占用，跳过")
print('saved memory.pdf / memory.png')
