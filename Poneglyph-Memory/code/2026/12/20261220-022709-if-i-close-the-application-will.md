# If I close the application, will the Train Brain Now stop also ?
Date: 2026-12-20 02:27
Kind: code
Source: written inside Poneglyph (Developers Lounge). Private details were removed before saving.
---
You: If I close the application, will the Train Brain Now stop also ?
Poneglyph: Thank you for asking about what happens when you close the Poneglyph application. Based on the code and functionality described in the provided notes, closing the Poneglyph application will indeed stop any ongoing training processes.

### What Happens When You Close Poneglyph

1. **Current Training Session**: If a "Train Brain Now" session is currently running, it will be stopped when you close the Poneglyph application.
2. **Indefinite Training Loop**: If an indefinite training loop ("Train Brain Indefinitely") is active, it will also stop when you close the application.

### Why This Happens

- The code snippet provided in note [1] includes a function `StopTrainLoop()` that is called to halt any ongoing training loops.
- When you close Poneglyph, all running processes are terminated, including the training loop if it is active.

### Example Commands for Stopping Training

To manually stop a training session or loop, you can use the following commands in the Developers Lounge:

1. **Stop Current Training**:
   ```
   stop training
   ```

2. **Stop Indefinite Training Loop**:
   ```
   stop indefinite training
   ```

### Summary

Closing Poneglyph will automatically stop any active training sessions or loops, ensuring that your application is not running in the background unnecessarily. If you want to continue training without closing Poneglyph, you can use the "Train Brain Now" button repeatedly or enable automatic study mode by typing:

```
auto study on
```

This way, Poneglyph will automatically train whenever no game is running, and you won't need to manually start each session.
