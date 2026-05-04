import pandas as pd
import seaborn as sns
import matplotlib.pyplot as plt
import matplotlib.colors as mcolors

# 1. Configuration & Mappings
INPUT_FILE = 'data/8deck.txt'
OUTPUT_IMAGE = 'data/8d_bs.png'

# Map your specific raw indices to standard Blackjack notation
# (0 -> A, 1-8 -> 2-9, 9 -> 10/J/Q/K)
CARD_VALUE_MAP = {0: 'A', 1: '2', 2: '3', 3: '4', 4: '5', 
                  5: '6', 6: '7', 7: '8', 8: '9', 9: '10'}

# Standard ordering for the chart columns (2 -> 10 -> A)
DEALER_COLS_ORDER = ['A', '2', '3', '4', '5', '6', '7', '8', '9', '10']

# Define Action Abbreviations
ACTION_MAP = {
    'hit': 'H',
    'stand': 'S',
    'double_down': 'D',
    'split': 'P'
}

# 2. Define Custom Color Palette (mimicking image_0.png)
# S (Stand): Red, D (Double): Blue, H (Hit): Green, P (Split): Yellow
chart_colors = {
    'S': '#E74C3C',  # Red
    'D': '#3498DB',  # Blue
    'H': '#2ECC71',  # Green
    'P': '#F1C40F'   # Yellow
}

# 3. Create discrete colormap for Seaborn
palette_cmap = mcolors.ListedColormap([chart_colors[act] for act in ['S', 'D', 'H', 'P']])
palette_norm = mcolors.BoundaryNorm([0, 1, 2, 3, 4], palette_cmap.N)

def generate_strategy_image(file_path):
    # Dictionary to store structured results
    data = {}

    # Read and parse the raw strategy file
    try:
        with open(file_path, 'r') as f:
            for line in f:
                parts = line.split()
                if len(parts) < 4: continue
                
                # Parse inputs (0 1 2 action)
                p1 = int(parts[0])
                p2 = int(parts[1])
                d_up = int(parts[2])
                action = parts[3]

                # Map raw input to standard cards
                c1_val = CARD_VALUE_MAP[p1]
                c2_val = CARD_VALUE_MAP[p2]
                
                # Standardize player hand: Sort to make (A,2) and (2,A) identical
                sorted_hand = sorted((c1_val, c2_val), key=lambda x: str(x).replace('A','0')) # Simplified sorting key for 'A'
                hand_str = f"{sorted_hand[0]},{sorted_hand[1]}"
                
                # Convert actions (hit -> H)
                action_short = ACTION_MAP.get(action, action)

                if hand_str not in data:
                    data[hand_str] = {}
                data[hand_str][CARD_VALUE_MAP[d_up]] = action_short

        # 4. Data Processing with Pandas
        df = pd.DataFrame.from_dict(data, orient='index')
        df = df[DEALER_COLS_ORDER] # Reorder dealer columns
        
        # Sort Player Hands logically (Pair order, then totals)
        # Note: A simple string sort is often sufficient if pairs are listed first
        df.sort_index(inplace=True)

        # 1. Map actions to their numeric counterparts
        mapping = {'S': 0, 'D': 1, 'H': 2, 'P': 3}
        num_df = df.replace(mapping)

        # 2. Force every column to be numeric. 
        # Anything that isn't a number (like a missed string) becomes NaN
        for col in num_df.columns:
            num_df[col] = pd.to_numeric(num_df[col], errors='coerce')

        # 3. Fill any NaNs (missing data points or failed conversions) with -1
        num_df = num_df.fillna(-1)

        # 4. Final cast to float to satisfy the Matplotlib colorizer
        num_df = num_df.astype(float)

        # 5. Visualize with Seaborn and Matplotlib
        plt.figure(figsize=(12, 16)) # Size appropriate for ~100 hands
        
        # Draw Heatmap
        sns.heatmap(num_df, 
                    cmap=palette_cmap, 
                    norm=palette_norm,
                    annot=df,       # Overlay the text labels (H, S, D, P)
                    fmt='s',        # Text format string
                    linewidths=.5,  # Grid lines
                    cbar=False,     # No colorbar (using legend instead)
                    annot_kws={"size": 12, "weight": "bold"}) # Text styling

        # 6. Styling
        plt.title('DOUBLE EXPOSURE BLACKJACK BASIC STRATEGY', 
                  fontsize=18, fontweight='bold', pad=20)
        plt.xlabel('DEALER UPCARD', fontsize=14, fontweight='bold')
        plt.ylabel('PLAYER HAND', fontsize=14, fontweight='bold')
        plt.xticks(rotation=0) # Keeps 'A' from rotating

        # Create custom Legend (mimicking image_0.png key)
        from matplotlib.patches import Patch
        legend_elements = [Patch(facecolor=chart_colors[v], edgecolor='black', label=f"{k}: {v.upper()}") 
                           for k, v in ACTION_MAP.items()]
        plt.legend(handles=legend_elements, loc='upper right', bbox_to_anchor=(1.25, 1), 
                   title='KEY', fontsize=12, title_fontsize=13)

        # Save Image
        plt.tight_layout()
        plt.savefig(OUTPUT_IMAGE, dpi=100) # dpi=100 is good for standard screens
        print(f"Strategy chart successfully saved to {OUTPUT_IMAGE}")
        
    except FileNotFoundError:
        print(f"Error: Raw data file '{file_path}' not found.")

if __name__ == "__main__":
    # Call function
    generate_strategy_image(INPUT_FILE)