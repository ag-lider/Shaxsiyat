# Shaxsiyat - Uzbek personality test

Final group project (Team AG) for **Computer Programming (4-CPR-10-386)**, Central Asian University, Fall 2026-2027. It started as the midterm project.

- **Author:** Xushnudbek Yakubov Faxriddin o'g'li (Student ID 260290), solo developer
- **Language:** C++ with Qt Widgets
- **Other project of the team:** [Imposterism](https://github.com/ag-lider/imposterism-botv2) (Telegram game bot)

## What the program does
Shaxsiyat is a 16-type, MBTI-inspired personality test for Uzbek-speaking users. It is a self-reflection tool, not a diagnosis.

- 100 questions on 20 pages, with seven answer choices each and a progress indicator
- A question map window to jump between questions
- Automatic scoring of four preference pairs (E/I, S/N, T/F, J/P) into a four-letter type such as INTJ or ENFP
- A result screen with a description, strengths and challenges
- Result actions: share (copy the text) and retake the test
- A guide to all 16 personality types in Uzbek

Each answer is scored from -3 to +3. Some questions are reverse-scored so that the direction of the wording does not change the result. The program runs locally and needs no account or online database.

## Screens
Main menu, test rules, question pages, question map window, result and sharing, all 16 types.

## C++ concepts used
Functions, loops and conditionals, input validation, arrays/vectors, strings (`QString`), structs or classes, counters and score totals, Qt layouts, signals and slots, clipboard handling.

## How to compile and run
Requirements: Qt (Widgets) and a C++ compiler, for example Qt Creator with MinGW or MSVC on Windows.

1. Clone the repository:
   ```bash
   git clone https://github.com/ag-lider/Shaxsiyat.git
   ```
2. Open the project file inside the `Shaxsiyat/` folder (`.pro` or `CMakeLists.txt`) in Qt Creator.
3. Choose a Qt kit, then press **Build** and **Run**.

## Sample use
1. In the main menu press **Start test** and read the rules.
2. Answer each question with one of the seven choices. Use the question map to jump to any question.
3. After the last question, read your four-letter type and its description.
4. Press **Share** to copy the result, **Retake** to start again, or open the guide to read all 16 types.

## Screenshots
Add images to a `docs/` folder and link them here:

```
![Main menu](docs/menu.png)
![Result](docs/result.png)
```

## Testing
The test table is in the project report (`AG_Report.pdf`).

## AI acknowledgement
AI tools, including Claude, wrote most of the code from the author's prompts. The author tested and fixed it, and can explain every part. AI-generated code is acknowledged in the source comments.
