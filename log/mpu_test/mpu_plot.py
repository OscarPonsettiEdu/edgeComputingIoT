import pandas as pd
import matplotlib.pyplot as plt

try:
    df = pd.read_csv('session.csv', comment='#')
    df.columns = df.columns.str.strip()
    
    t = df['t_s']
    ax, ay, az = df['ax_g'], df['ay_g'], df['az_g']
    gx, gy, gz = df['gx_dps'], df['gy_dps'], df['gz_dps']

    plt.figure(figsize=(12, 8))

    plt.subplot(2, 1, 1)
    plt.plot(t, ax, label='ax')
    plt.plot(t, ay, label='ay')
    plt.plot(t, az, label='az')
    plt.title('Accelerometro (g)')
    plt.ylabel('Forza (g)')
    plt.legend(loc='upper right')
    plt.grid(True)

    plt.subplot(2, 1, 2)
    plt.plot(t, gx, label='gx')
    plt.plot(t, gy, label='gy')
    plt.plot(t, gz, label='gz')
    plt.title('Giroscopio (dps)')
    plt.ylabel('Rotazione (dps)')
    plt.xlabel('Tempo (secondi)')
    plt.legend(loc='upper right')
    plt.grid(True)

    plt.tight_layout()
    plt.savefig('imu_test2_display.png')
except Exception as e:
    print(e)