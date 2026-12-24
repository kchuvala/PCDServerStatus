# todo

- This is already too big (2100+ lines); break it up into functional modules
  - `./src` for the .cpp/.h files
  - `./res` (?) for  icons and other binary stuff
  - `./docs` for Doxygen stuff
  - `./bin` for output(?)
  
- Add an MET display, perhaps below GMT.
- Make MET/GMT relative size adjustable - MET drawn as a % of GMT.  Allow user to change scale on the fly with keyboard or mouse
- Add a Help screen/window
- Add keyboard shortcuts for help, settings, and the major functions.  
- Make sure help the  screen tracks with changes
- Add a GMT offset in seconds for leap year deltas between spacecraft time and ground time
- Add support for optional command lineargs for most/all of the options.
- Create a test plan.  
- Maybe hand this to Claude and let it riff on creating automated tests?
  - Otherwise, write as many automated tests as is reasonable/practical for a GUI-based app.
