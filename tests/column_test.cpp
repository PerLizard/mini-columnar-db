#include "Column.h"

#include <gtest/gtest.h>

#include <type_traits>

TEST(ColumnTest, InitiallyEmpty) {
    Column<int> column;

    EXPECT_TRUE(column.empty());
    EXPECT_EQ(column.size(), 0);
}

TEST(ColumnTest, AppendAndGet) {
    Column<int> column;

    column.append(42);
    column.append(7);

    EXPECT_FALSE(column.empty());
    EXPECT_EQ(column.size(), 2);
    EXPECT_EQ(column.get(0), 42);
    EXPECT_EQ(column.get(1), 7);
}

TEST(ColumnTest, GetOutOfBounds) {
    Column<int> column;

    column.append(42);

    EXPECT_THROW(column.get(1), std::out_of_range);
}

TEST(ColumnTest, PopBackReducesSize) {
    Column<int> column;
    column.append(1);
    column.append(2);
    column.append(3);

    column.popBack();
    ASSERT_EQ(column.size(), 2);
    EXPECT_EQ(column.get(0), 1);
    EXPECT_EQ(column.get(1), 2);

    column.popBack();
    ASSERT_EQ(column.size(), 1);
    EXPECT_EQ(column.get(0), 1);

    column.popBack();
    EXPECT_TRUE(column.empty());
    EXPECT_EQ(column.size(), 0);
}

TEST(ColumnTest, BooleanReadsReturnValues) {
    Column<bool> flags;
    static_assert(std::is_same_v<decltype(flags.get(0)), bool>);
    flags.append(true);
    flags.append(false);
    EXPECT_TRUE(flags.get(0));
    EXPECT_FALSE(flags.get(1));
    EXPECT_THROW(flags.get(2), std::out_of_range);
}
