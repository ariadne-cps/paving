/***************************************************************************
 *            tests/test_paving_view_coverage.cpp
 *
 *  Copyright 2026 Luca Geretti
 *
 ****************************************************************************/

/*
 *  This file is part of Ariadne Paving.
 *
 *  Ariadne Paving is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  Ariadne Paving is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with Ariadne Paving.  If not, see <https://www.gnu.org/licenses/>.
 */

/** @file tests/test_paving_view_coverage.cpp
 *  @brief Cover cell-view iteration, handle copies, and adapter dispatch.
 */

#include <sstream>
#include <utility>

#include "logging/test_runner.hpp"
#include "paving/augmented_paving.hpp"
#include "paving/binary_tree_paving.hpp"
#include "paving/grid_cell.hpp"
#include "paving/paving_cell_operations.hpp"
#include "paving/robdd_paving.hpp"
#include "set/function_set.hpp"

#include "ariadne-testing.hpp"

using namespace Ariadne;

class TestPavingViewCoverage : public Ariadne::Testing::ContextFixture {
  public:
    using ContextFixture::ContextFixture;

    Void test_cell_view_iteration_and_queries() {
        Grid grid(1u);
        BinaryTreePaving paving(grid);
        const GridCell root = paving.root_cell();
        paving.adjoin(root.split(true));

        PavingCellView view(paving, root.split(true));
        ARIADNE_TESTING_PROVE(view.dimension() == 1u);
        ARIADNE_TESTING_PROVE(view.superset(root.split(true).split(false)));

        // Snapshot iteration, including handle copy and assignment.
        SizeType count = 0u;
        auto it = view.begin();
        const auto end = view.end();
        for (; it != end; ++it) {
            ++count;
        }
        ARIADNE_TESTING_PROVE(count == 1u);
        auto copied = it;
        ARIADNE_TESTING_PROVE(copied == end);
        copied = view.begin();
        ARIADNE_TESTING_PROVE(copied != end);

        // Bounding box over the enabled leaves of the view.
        const UpperBoxType bounds = view.bounding_box();
        ARIADNE_TESTING_PROVE(bounds.dimension() == 1u);

        // Geometric queries against exact boxes.
        const ExactBoxType whole({
            {0, 1}
        });
        const ExactBoxType outside({
            {2, 3}
        });
        (void)view.inside(root.split(true).box());
        (void)view.inside(outside);
        ARIADNE_TESTING_PROVE(definitely(view.separated(outside)));
        ARIADNE_TESTING_PROVE(definitely(view.overlaps(whole)));
        (void)view.overlaps(outside);

        // View preconditions: wrong grid and root outside the paving root.
        Grid foreign(3u);
        ARIADNE_TESTING_EXPECT_EXCEPTION((void)PavingCellView(paving, GridCell(foreign, 0u, BinaryWord{})));
        // superset with a cell from a different grid throws.
        ARIADNE_TESTING_EXPECT_EXCEPTION((void)view.superset(GridCell(foreign, 0u, BinaryWord{})));
    }

    Void test_handle_copy_and_assignment() {
        Grid grid(1u);
        Paving first(new BinaryTreePaving(grid));
        first.set_root_cell(true);
        Paving copied(first);
        Paving assigned(new BinaryTreePaving(grid));
        assigned = first;
        Paving& self_ref = first;
        first = self_ref;
        ARIADNE_TESTING_PROVE(copied.superset(first.root_cell()));
        ARIADNE_TESTING_PROVE(assigned.superset(first.root_cell()));

        BinaryTreePaving tree(grid);
        tree.set_root_cell(true);
        PavingInterface& iface = tree;
        {
            SubPaving view = iface.branch(false);
            SubPaving copy_assigned = iface.branch(true);
            copy_assigned = view;
            SubPaving move_assigned = iface.branch(true);
            move_assigned = std::move(copy_assigned);
            SubPaving& view_ref = view;
            view = view_ref;
            auto it = view.begin();
            auto& it_ref = it;
            it = it_ref;
            ARIADNE_TESTING_PROVE(move_assigned.root_cell().dimension() == 1u);
            ARIADNE_TESTING_PROVE(view.root_cell().dimension() == 1u);
        }
    }

    Void test_robdd_view_adapter_dispatch() {
        Grid grid(1u);
        GridCell root(grid, 0u, BinaryWord{});
        RobddManager manager;
        RobddPaving paving(manager, root, manager.constant(true), 0u);
        PavingInterface& iface = paving;
        SubPaving left = iface.branch(false);
        SubPaving left_copy(left);
        ARIADNE_TESTING_PROVE(left.superset(root.split(false)));
        ARIADNE_TESTING_PROVE(left_copy.superset(root.split(false)));
        SubPaving grandchild = static_cast<const SubPavingInterface&>(left).branch(true);
        ARIADNE_TESTING_PROVE(grandchild.root_cell() == root.split(false).split(true));
        SizeType count = 0u;
        for (auto it = left.begin(); it != left.end(); ++it) {
            ++count;
        }
        ARIADNE_TESTING_PROVE(count >= 1u);
        std::ostringstream os;
        os << left;
        ARIADNE_TESTING_PROVE(!os.str().empty());
    }

    Void test_augmented_paving_constructors_and_intersect() {
        Grid grid(2u);
        EffectiveVectorMultivariateFunction mapping = EffectiveVectorMultivariateFunction::identity(2u);
        AugmentedPaving from_grid(grid, mapping);
        AugmentedPaving from_tree(BinaryTreePaving(grid), mapping);
        ARIADNE_TESTING_PROVE(from_grid.dimension() == 2u);
        ARIADNE_TESTING_PROVE(from_tree.dimension() == 2u);
        ARIADNE_TESTING_PROVE(not intersect(from_grid, from_tree));
    }

    Void test_assign_on_same_grid() {
        Grid grid(2u);
        GridCell root(grid, 0u, BinaryWord{});
        GridCell target = root.split(false);
        target.assign_on_same_grid(root.split(true));
        ARIADNE_TESTING_PROVE(target.box() == root.split(true).box());
        Grid other(3u);
        GridCell foreign(other, 0u, BinaryWord{});
        ARIADNE_TESTING_EXPECT_EXCEPTION(target.assign_on_same_grid(foreign));
    }
};

int main(int argc, char** argv) {
    ARIADNE_TESTING_SUITE("test_paving_view_coverage");
    ARIADNE_TESTING_ADD_TEST(TestPavingViewCoverage, test_cell_view_iteration_and_queries);
    ARIADNE_TESTING_ADD_TEST(TestPavingViewCoverage, test_handle_copy_and_assignment);
    ARIADNE_TESTING_ADD_TEST(TestPavingViewCoverage, test_robdd_view_adapter_dispatch);
    ARIADNE_TESTING_ADD_TEST(TestPavingViewCoverage, test_augmented_paving_constructors_and_intersect);
    ARIADNE_TESTING_ADD_TEST(TestPavingViewCoverage, test_assign_on_same_grid);
    return Ariadne::Testing::run_logging_suite(ariadne_test_suite, argc, argv);
}
