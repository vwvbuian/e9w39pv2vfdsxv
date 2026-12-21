import csv
import numpy as np
import matplotlib.pyplot as plt
from matplotlib.ticker import FuncFormatter

def load(path):
    rows = {}
    with open(path, newline='') as f:
        for r in csv.DictReader(f):
            rows[(r['axis'], r['name'])] = r
    return rows

final = load('results_scaling_final.csv')
pyro  = load('results_pyro.csv')

THRESHOLD = 2000

def plot(conf):
    X      = np.array(conf['x'], dtype=float)
    fnames = conf['fnames']; pnames = conf['pnames']
    faxis  = conf['faxis'];  paxis  = conf['paxis']

    ours = np.array([float(final[(faxis, n)]['wall']) for n in fnames])
    cand = np.array([int(final[(faxis, n)]['candidates']) for n in fnames])
    py   = np.array([float(pyro[(paxis, n)]['wall']) if (paxis, n) in pyro else np.nan
                     for n in pnames])

    fig, ax1 = plt.subplots(figsize=(4.5, 2.3))
    ax1.plot(X, ours, 'o-', color='#1f77b4', lw=1.8)
    ax1.plot(X, py,   'o-', color='#e67e22', lw=1.8)

    # 只给第一个超时点标红叉（该点仍画出真实时间值）
    tn = conf.get('timeout_name')
    if tn:
        idx = pnames.index(tn)
        ax1.scatter([X[idx]], [THRESHOLD], marker='x', s=120, color='red', zorder=5)

    # ylim 动态：容纳真实最大值，且保留 2000 虚线
    maxv = max(np.nanmax(ours), np.nanmax(py))
    ceil = max(THRESHOLD, maxv) * 1.12
    ax1.set_ylim(1, ceil)
    ax1.axhline(THRESHOLD, ls='--', lw=1, color='gray', alpha=0.7)
    ax1.set_ylabel('Wall time (s)')
    ax1.set_xlabel(conf['xlabel'], fontweight='bold')

    ax2 = ax1.twinx()
    ax2.bar(X, cand, width=conf['width'], alpha=0.35, color='#3a9a6d')
    ax2.set_ylabel('Candidates (#)')
    ax2.set_ylim(0, max(cand)*1.1)
    ax2.yaxis.set_major_formatter(FuncFormatter(lambda x, _: '0' if x == 0 else f'{x/1e6:.3g}e6'))

    plt.tight_layout()
    #plt.savefig(conf['fname'] + '.png', dpi=150)
    try:
        plt.savefig(conf['fname'] + '.pdf')
    except PermissionError:
        print('pdf 占用，跳过:', conf['fname'])
    plt.close(fig)
    print('saved:', conf['fname'])

confs = [
    dict(fname='new_cpp_col_sca_tpcds3', xlabel='tpcds_3(Columns[#])',
         x=[20,25,30,35,40,45,50,55,60,65,70,75,80,85,90,95,100],
         faxis='col_ss',
         fnames=['col_20','col_25','col_30','col_35','col_40','col_45','col_50','col_55','col_60','col_65',
                 'col_70','col_75','col_80','col_85','col_90','col_95','col_100'],
         paxis='col',
         pnames=['col_20','col_25','col_30','col_35','col_40','col_45','col_50','col_55','col_60','col_65',
                 'col_70','col_75','col_80','col_85','col_90','col_95','col_100'],
         width=1.5, timeout_name='col_80'),
    dict(fname='new_cpp_col_sca_ncvoter', xlabel='ncvoter(Columns[#])',
         x=[20,25,30,35,40,45,50,55,60,65],
         faxis='col_nc',
         fnames=['nc_20','nc_25','nc_30','nc_35','nc_40','nc_45','nc_50','nc_55','nc_60','nc_65'],
         paxis='col',
         pnames=['nc_20','nc_25','nc_30','nc_35','nc_40','nc_45','nc_50','nc_55','nc_60','nc_65'],
         width=1.5, timeout_name='nc_65'),
    dict(fname='new_cpp_row_sca_tpcds3_col80', xlabel='tpcds_3_Col80(Rows[%])',
         x=[10,20,30,40,50,60,70,80,90,100],
         faxis='row_ss',
         fnames=['ss_col80row_100000','ss_col80row_200000','ss_col80row_300000','ss_col80row_400000','ss_col80row_500000',
                 'ss_col80row_600000','ss_col80row_700000','ss_col80row_800000','ss_col80row_900000','ss_col80row_1000000'],
         paxis='row',
         pnames=['ss_col80row_100000','ss_col80row_200000','ss_col80row_300000','ss_col80row_400000','ss_col80row_500000',
                 'ss_col80row_600000','ss_col80row_700000','ss_col80row_800000','ss_col80row_900000','ss_col80row_1000000'],
         width=2.2, timeout_name='ss_col80row_900000'),
    dict(fname='new_cpp_row_sca_ncvoter_col50', xlabel='ncvoter_Col50(Rows[%])',
         x=[10,20,30,40,50,60,70,80,90,100],
         faxis='row_nc',
         fnames=['nc_col_50_row100000','nc_col_50_row200000','nc_col_50_row300000','nc_col_50_row400000','nc_col_50_row500000',
                 'nc_col_50_row600000','nc_col_50_row700000','nc_col_50_row800000','nc_col_50_row900000','nc_col_50_row1000000'],
         paxis='row',
         pnames=['nc_col_50_row100000','nc_col_50_row200000','nc_col_50_row300000','nc_col_50_row400000','nc_col_50_row500000',
                 'nc_col_50_row600000','nc_col_50_row700000','nc_col_50_row800000','nc_col_50_row900000','nc_col_50_row1000000'],
         width=2.2),
]

for c in confs:
    plot(c)
