import pandas as pd
import numpy as np
import matplotlib.pyplot as plt
from scipy.optimize import curve_fit

filename = "data8.txt"
print("reading...")
# Load the data from the .txt file
data = pd.read_csv(filename, delim_whitespace=True)

print("processing...")
# Get the time and voltage columns (assuming V(n004) is the relevant square wave signal)
time = data['time']
voltage = data['V(n004)']  # For frequency detection
voltage_n006 = data['V(n006)']  # Voltage to plot

# Check if time is in milliseconds, and if so, convert to seconds
if time.max() > 100:  # Assuming time in milliseconds if max time > 100
    time = time / 1000  # Convert from ms to seconds

# Determine the midpoint voltage to find HIGH and LOW transitions
mid_level = (max(voltage) + min(voltage)) / 2

# Identify where voltage crosses the midpoint to detect edges
crossings = np.where(np.diff(np.sign(voltage - mid_level)))[0]

# Calculate the period by finding the time intervals between successive full cycles
frequencies = []
valid_indices = []

for i in range(1, len(crossings) - 1, 2):  # Step by 2 to get full cycles
    start = time[crossings[i - 1]]
    end = time[crossings[i + 1]]
    period = end - start
    frequencies.append(1 / period)
    valid_indices.append(crossings[i])  # Store the index for valid frequency points

# Remove the first frequency (outlier) and its corresponding voltage value
frequencies = frequencies[1:]
valid_indices = valid_indices[1:]
time = time[valid_indices]  # Adjust time to align with the updated valid indices
voltage_n006 = voltage_n006[valid_indices]  # Adjust voltage to align with the updated valid indices

# Create a DataFrame for valid frequency data
freq_data = pd.DataFrame({
    'Time': time,
    'Frequency (Hz)': frequencies,
    'V(n006)': voltage_n006
})

# Define regression models
def linear_model(x, a, b):
    return a * x + b

def quadratic_model(x, a, b, c):
    return a * x**2 + b * x + c

def exponential_model(x, a, b, c):
    return a * np.exp(b * x) + c

def logarithmic_model(x, a, b):
    return a * np.log(x) + b

def power_model(x, a, b):
    return a * x**b

# Custom R^2 calculation
def calculate_r2(y_true, y_pred):
    ss_total = np.sum((y_true - np.mean(y_true))**2)
    ss_residual = np.sum((y_true - y_pred)**2)
    return 1 - (ss_residual / ss_total)

# Dictionary of models to test
models = {
    "Linear": (linear_model, 2),
    "Quadratic": (quadratic_model, 3),
    "Exponential": (exponential_model, 3),
    "Logarithmic": (logarithmic_model, 2),
    "Power": (power_model, 2)
}

x = freq_data['Frequency (Hz)'].values
y = freq_data['V(n006)'].values

best_model = None
best_r2 = -np.inf
best_fit_params = None
best_model_name = ""

for name, (model, num_params) in models.items():
    try:
        # Fit the model
        params, _ = curve_fit(model, x, y, maxfev=10000)
        # Predict and calculate R^2
        y_pred = model(x, *params)
        r2 = calculate_r2(y, y_pred)
        if r2 > best_r2:
            best_r2 = r2
            best_fit_params = params
            best_model_name = name
            best_model = model
    except Exception as e:
        print(f"Could not fit model {name}: {e}")

# Generate the trendline from the best model
trendline = best_model(x, *best_fit_params)

# Create the formula string for the trendline
if best_model_name == "Linear":
    formula = f"y = {best_fit_params[0]:.3f}x + {best_fit_params[1]:.3f}"
elif best_model_name == "Quadratic":
    formula = f"y = {best_fit_params[0]:.3f}x² + {best_fit_params[1]:.3f}x + {best_fit_params[2]:.3f}"
elif best_model_name == "Exponential":
    formula = f"y = {best_fit_params[0]:.3f}e^({best_fit_params[1]:.3f}x) + {best_fit_params[2]:.3f}"
elif best_model_name == "Logarithmic":
    formula = f"y = {best_fit_params[0]:.3f}ln(x) + {best_fit_params[1]:.3f}"
elif best_model_name == "Power":
    formula = f"y = {best_fit_params[0]:.3f}x^{best_fit_params[1]:.3f}"

# Print the formula in the terminal
print(f"The best model is {best_model_name} with R² = {best_r2:.3f}")
print(f"Trendline formula: {formula}")

# Plot V(n006) vs Frequency with the best regression line
plt.figure(figsize=(10, 6))
plt.scatter(x, y, color='blue', label='V(n006) Data')

# Plot the trendline (red line)
plt.plot(x, trendline, color='red', label=f'{best_model_name} Trendline (R² = {best_r2:.3f})')

# Add the formula to the plot
plt.text(0.05, 0.95, f'{best_model_name} Formula: {formula}', transform=plt.gca().transAxes, fontsize=12,
         verticalalignment='top', horizontalalignment='left', color='black', bbox=dict(facecolor='white', alpha=0.7))

# Set the x-axis to cover the appropriate range
plt.xlim(min(x) - 0.1 * min(x), max(x) + 0.1 * max(x))

# Set labels and title
plt.title('Voltage at V(n006) vs Frequency with Best Fit Trendline')
plt.xlabel('Frequency (Hz)')
plt.ylabel('Voltage at V(n006)')
plt.grid(True)
plt.legend()

# Show the plot
plt.show()

# Save the filtered data with the new frequency column to a CSV file
output_filename = f'filtered_output_with_frequency_{filename}.csv'
freq_data.to_csv(output_filename, index=False)

print(f"Data saved to '{output_filename}' with rows containing valid frequency values only.")
