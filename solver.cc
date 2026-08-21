#include "solver.h"
#include <cassert>
#include <cstdlib>
#include <cstdio>
#include <iostream>
#include <fstream>
#include <sstream>
#include <algorithm>

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
namespace py = pybind11;

Solver::Solver (std::string filename) {
  assert(FileExists(filename));
  
  // store input text
std::ifstream f(filename);
std::stringstream buffer;
buffer << f.rdbuf();
input_text_ = buffer.str();
  
  // Initialize the table, read the data from the textfile
  bool init_ok = table_.Init(filename);
  
  if (init_ok) {
    SolverSpeed current_algo;
    for ( int i = 0; i < 3; i++) {
      // Try the 3 algorithms in consecutive passes in  order of complexity 
      // so easier parts of the puzzle get deduced by Fast
      current_algo = kRank[i];
      int remaining = RunLogicTilPossible(current_algo);
      if ( remaining == 0 ) {
        // Break out if a solution was already found
        break;
      }
    }

  }
  else {
    std::cout << "Unable to initialize table.\n";
  }
}

std::string Solver::get_input_text() const {
    return input_text_;
}

std::vector<std::vector<int>> Solver::get_table() {
    std::vector<std::vector<int>> out;

    for (int r = 0; r < table_.get_height(); ++r) {
        Line* row = table_.get_row(r);
        const LineState& state = row->get_state();
        out.emplace_back(state.begin(), state.end());
    }

    return out;
}

void Solver::output() {
  table_.PrintTable();
  table_.PrintTableToFile();
  table_.WriteToPng();
}

std::vector<std::vector<int>> Solver::get_row_clues() {
    std::vector<std::vector<int>> out;

    for (int i = 0; i < table_.get_height(); ++i)
        out.push_back(table_.get_row(i)->get_clues());

    return out;
}

std::vector<std::vector<int>> Solver::get_col_clues() {
    std::vector<std::vector<int>> out;

    for (int i = 0; i < table_.get_width(); ++i)
        out.push_back(table_.get_col(i)->get_clues());

    return out;
}

bool FileExists(const std::string& filename) noexcept
{
  std::fstream f;
  f.open(filename.c_str(),std::ios::in);
  return f.is_open();
}


int Solver::RunLogicTilPossible(SolverSpeed algorithm) {
  int count = 0;
  int remaining = table_.NumberOfCells();
  // We Loop until some cells can be determined by the linesolver logic passes
  do {
    count = Loop(algorithm);
    remaining -= count;
    // Everything gets put back 
    table_.PutEverythingOnHeap();
  } while (count > 0);
  return remaining;
}

// Returns number of updated cells
int Solver::Loop (SolverSpeed algorithm) {

  int count = 0;
  LineHeap & heap = table_.get_heap();
  while (!heap.empty()) {
    // Pop a line off the heap and try to solve it, until the heap is empty
    Line* current_line = heap.top();
    current_line->workline();
    count += SolveAndUpdate(current_line, algorithm);
    heap.pop();
  }
  return count;
}
// Returns number of updated cells
int Solver::SolveAndUpdate (Line* workline, SolverSpeed algorithm) {
  LineSolverFast fast_solver;
  LineSolverDynamic dynamic_solver;
  LineSolver  normal_solver;
  LineHeap & heap = table_.get_heap();
  // Create a veector to put the results in
  std::vector<int>* res = new std::vector<int>;
  
  // Choose the right algorithm object
  switch( algorithm ) {
  case kFast:
    fast_solver.Solve(workline, res);
    break;
  case kDynamic:
    dynamic_solver.Solve(workline, res);
    break;
  case kNormal:
    normal_solver.Solve(workline, res);
    break;
  }
  std::vector<int>& result = *res;
  LineState & new_state = workline->get_state();
  // Loop through the resulting indices and put those
  // perpendicular lines back to the heap affected by the changes
  for (int i = 0; i < result.size(); i++ ) {
    switch(workline->get_type()) {
    case kColumn:
      {
        Line* row_to_write = table_.get_row(result[i]);
        // Put it back to the heap 
        heap.push(row_to_write);
        switch (new_state[result[i]]){
        case kBlack:
          {
            row_to_write->Black(workline->get_index());
            break;
          }
        case kWhite:
          {
            row_to_write->White(workline->get_index());
            break;
          }
        }
        break;
      }
    case kRow:
      {
        Line* col_to_write = table_.get_col(result[i]);
        // Put it back to the heap 
        heap.push(col_to_write);
        switch (new_state[result[i]]){
        case kBlack:
          {
            col_to_write->Black(workline->get_index());
            break;
          }
        case kWhite:
          {
            col_to_write->White(workline->get_index());
            break;
          }
        }
        break;
      }
    }
  }
  return result.size();
}

// hrm.
PYBIND11_MODULE(solver, m) {
    py::class_<Solver>(m, "Solver")
        .def(py::init<std::string>())
        .def("get_table", &Solver::get_table)
        .def("output", &Solver::output)
        .def("get_row_clues", &Solver::get_row_clues)
        .def("get_col_clues", &Solver::get_col_clues);
        
    m.def("file_exists", &FileExists);
    
    py::class_<Table>(m, "Table")
    /* expose desired Table methods here */;
}

int main(int argc, char* argv[])
{
  std::cout << "Nonogram solver 1.0-rc\n";
  if (argc == 1)
  {
    std::cout << "Please specify the input file\n";
    return 1;
  }
  std::cout << "Initializing solver with: "  << argv[1] << "\n";
  if (!FileExists(argv[1]))
  {
    std::cout << "File '" << argv[1] << "' cannot be found\n";
    return 1;
  }
  try
  {
    Solver solver(argv[1]);
    solver.output();
  }
  catch (std::exception& e)
  {
    std::cout << e.what() << '\n';
    return 1;
  }
  return 0;
}
