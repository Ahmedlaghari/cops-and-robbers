#include "Hungarian.h"

#include <cstdint>

namespace cr
{
    DynArray<int> AssignRowsToColumns(const DynArray<DynArray<int>>& cost)
    {
        const int rows = cost.Num();
        DynArray<int> columnOfRow;
        if (rows == 0)
        {
            return columnOfRow;
        }
        const int columns = cost[0].Num();
        CR_ASSERT(rows <= columns);

        // Each row and column has a price, kept so that
        //     cost - rowPrice - columnPrice >= 0   for every pair.
        // A pair where this is exactly 0 is "free". A full matching that uses
        // only free pairs must be the cheapest one.
        //
        // We add one row at a time. From the new row we grow a tree of free
        // pairs; when it gets stuck, we change the prices just enough to make
        // one more pair free. When the tree reaches an unmatched column, we
        // shift the matches along the path back to the new row.
        //
        // Column number "columns" is an extra one that holds the new row.
        const int extra = columns;
        constexpr std::int64_t Huge = INT64_MAX / 4;
        DynArray<std::int64_t> rowPrice, columnPrice;
        DynArray<int> rowOfColumn;
        rowPrice.Resize(rows, 0);
        columnPrice.Resize(columns + 1, 0);
        rowOfColumn.Resize(columns + 1, -1);

        for (int newRow = 0; newRow < rows; ++newRow)
        {
            DynArray<std::int64_t> gap;     // smallest "cost - prices" from the tree to each column
            DynArray<int> cameFrom;         // the tree column that gave that gap
            DynArray<bool> inTree;
            gap.Resize(columns + 1, Huge);
            cameFrom.Resize(columns + 1, extra);
            inTree.Resize(columns + 1, false);

            rowOfColumn[extra] = newRow;
            int column = extra;
            while (rowOfColumn[column] != -1)
            {
                inTree[column] = true;
                const int row = rowOfColumn[column];
                int nearest = -1;
                for (int c = 0; c < columns; ++c)
                {
                    if (inTree[c])
                    {
                        continue;
                    }
                    const std::int64_t reduced = cost[row][c] - rowPrice[row] - columnPrice[c];
                    if (reduced < gap[c])
                    {
                        gap[c] = reduced;
                        cameFrom[c] = column;
                    }
                    if (nearest == -1 || gap[c] < gap[nearest])
                    {
                        nearest = c;
                    }
                }
                const std::int64_t change = gap[nearest];
                for (int c = 0; c <= columns; ++c)
                {
                    if (inTree[c])
                    {
                        rowPrice[rowOfColumn[c]] += change;
                        columnPrice[c] -= change;
                    }
                    else
                    {
                        gap[c] -= change;
                    }
                }
                column = nearest;
            }
            while (column != extra)
            {
                rowOfColumn[column] = rowOfColumn[cameFrom[column]];
                column = cameFrom[column];
            }
        }

        columnOfRow.Resize(rows, -1);
        for (int c = 0; c < columns; ++c)
        {
            if (rowOfColumn[c] != -1)
            {
                columnOfRow[rowOfColumn[c]] = c;
            }
        }
        return columnOfRow;
    }
}
