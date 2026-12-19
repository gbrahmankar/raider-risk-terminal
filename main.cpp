#include <cstdint>
#include <string_view>

#include <iostream>
#include <unordered_map>

namespace risk 
{

using AccountId    = uint32_t;
using InstrumentId = uint32_t;
using OrderId      = uint64_t;
using TimestampNs  = uint64_t;

constexpr int64_t PRICE_SCALE = 10000;
using Price    = int64_t;
using Quantity = int64_t;
using Notional = int64_t;

enum class Side : uint8_t 
{
    Buy  = 1,
    Sell = 2
};

enum class OrderType : uint8_t 
{
    Limit  = 1,
    Market = 2
};

enum class OrderStatus : uint8_t 
{
    Open            = 1,
    PartiallyFilled = 2,
    Filled          = 3,
    Canceled        = 4,
    Rejected        = 5
};

enum class RejectReason : uint16_t 
{
    None = 0,
    InvalidQuantity,
    InvalidPrice,
    InvalidTickSize,
    SymbolHalted,
    UnknownInstrument,
    UnknownAccount,
    AccountSuspended,
    MaxOrderQtyExceeded,
    MaxNotionalExceeded,
    PriceCollarBreached,
    NotionalOverflow,
    // Order lifecycle reasons
    DuplicateOrderId,
    UnknownOrder,
    OrderNotActive,
    AccountMismatch,
    InvalidModifyQty
};

constexpr std::string_view to_string(RejectReason reason) noexcept 
{
    switch (reason) 
    {
        case RejectReason::None:                return "ACCEPTED";
        case RejectReason::InvalidQuantity:     return "INVALID_QUANTITY";
        case RejectReason::InvalidPrice:        return "INVALID_PRICE";
        case RejectReason::InvalidTickSize:     return "INVALID_TICK_SIZE";
        case RejectReason::SymbolHalted:        return "SYMBOL_HALTED";
        case RejectReason::UnknownInstrument:   return "UNKNOWN_INSTRUMENT";
        case RejectReason::UnknownAccount:      return "UNKNOWN_ACCOUNT";
        case RejectReason::AccountSuspended:    return "ACCOUNT_SUSPENDED";
        case RejectReason::MaxOrderQtyExceeded: return "MAX_ORDER_QTY_EXCEEDED";
        case RejectReason::MaxNotionalExceeded: return "MAX_NOTIONAL_EXCEEDED";
        case RejectReason::PriceCollarBreached: return "PRICE_COLLAR_BREACHED";
        case RejectReason::NotionalOverflow:    return "NOTIONAL_OVERFLOW";
        case RejectReason::DuplicateOrderId:    return "DUPLICATE_ORDER_ID";
        case RejectReason::UnknownOrder:        return "UNKNOWN_ORDER";
        case RejectReason::OrderNotActive:      return "ORDER_NOT_ACTIVE";
        case RejectReason::AccountMismatch:     return "ACCOUNT_MISMATCH";
        case RejectReason::InvalidModifyQty:    return "INVALID_MODIFY_QTY";
    }

    return "UNKNOWN";
}

} // namespace risk

///////////////////////////////////////////////////////////////

namespace risk 
{

struct Order 
{
    OrderId      order_id{0};
    TimestampNs  timestamp_ns{0};
    Price        price{0};
    Quantity     quantity{0};
    AccountId    account_id{0};
    InstrumentId instrument_id{0};
    Side         side{Side::Buy};
    OrderType    type{OrderType::Limit};
};

// Request to modify price and/or total quantity of an existing order
struct ModifyOrderRequest 
{
    OrderId     order_id{0};      // Target order to modify
    TimestampNs timestamp_ns{0};
    Price       new_price{0};
    Quantity    new_quantity{0};  // New total order quantity (including filled_qty)
    AccountId   account_id{0};
};

// Request to cancel an existing working order
struct CancelOrderRequest 
{
    OrderId     order_id{0};
    TimestampNs timestamp_ns{0};
    AccountId   account_id{0};
};

// Internal state of a working order tracked by the risk engine
struct TrackedOrder 
{
    OrderId      order_id{0};
    Price        price{0};
    Quantity     total_qty{0};
    Quantity     filled_qty{0};
    AccountId    account_id{0};
    InstrumentId instrument_id{0};
    Side         side{Side::Buy};
    OrderType    type{OrderType::Limit};
    OrderStatus  status{OrderStatus::Open};

    [[nodiscard]] constexpr bool is_working() const noexcept 
    {
        return status == OrderStatus::Open || status == OrderStatus::PartiallyFilled;
    }

    [[nodiscard]] constexpr Quantity leaves_qty() const noexcept 
    {
        return total_qty - filled_qty;
    }
};

struct InstrumentState 
{
    InstrumentId instrument_id{0};
    Price        last_trade_price{0};
    Price        reference_price{0};
    Price        tick_size{1};         // e.g., 50 = 0.0050
    Quantity     max_order_qty{0};
    Notional     max_order_notional{0};
    uint32_t     collar_bps{500};
    bool         is_halted{false};
};

struct AccountLimits 
{
    AccountId account_id{0};
    Notional  max_single_order_notional{0};
    bool      is_active{true};
};

struct RiskDecision 
{
    OrderId      order_id{0};
    RejectReason reason{RejectReason::None};

    [[nodiscard]] constexpr bool is_accepted() const noexcept 
    {
        return reason == RejectReason::None;
    }
};

} // namespace risk

///////////////////////////////////////////////////////////////

namespace risk 
{

class PreTradeRiskEngine 
{
public:
    void upsert_instrument(const InstrumentState& inst) 
    {
        instruments_[inst.instrument_id] = inst;
    }

    void upsert_account(const AccountLimits& acct) 
    {
        accounts_[acct.account_id] = acct;
    }

    void on_market_tick(InstrumentId id, Price last_price) noexcept 
    {
        if (auto it = instruments_.find(id); it != instruments_.end() && last_price > 0) 
        {
            it->second.last_trade_price = last_price;
        }
    }

    // Simulated execution callback so Phase 1 can test partial fills before modify/cancel
    void on_fill(OrderId order_id, Quantity fill_qty) noexcept 
    {
        auto it = active_orders_.find(order_id);
        if (it == active_orders_.end() || !it->second.is_working()) return;

        TrackedOrder& ord = it->second;
        ord.filled_qty += fill_qty;
        if (ord.filled_qty >= ord.total_qty) 
        {
            ord.filled_qty = ord.total_qty;
            ord.status = OrderStatus::Filled;
        } 
        else 
        {
            ord.status = OrderStatus::PartiallyFilled;
        }
    }

    // 1. Validate & register a New Order
    [[nodiscard]] RiskDecision validate_new(const Order& order) 
    {
        if (active_orders_.contains(order.order_id)) 
        {
            return {order.order_id, RejectReason::DuplicateOrderId};
        }

        RejectReason reason = check_order_economics(
            order.account_id,
            order.instrument_id,
            order.type,
            order.price,
            order.quantity, // Full quantity is working on a new order
            order.quantity
        );

        if (reason != RejectReason::None) 
        {
            return {order.order_id, reason};
        }

        // Record order in active registry upon acceptance
        active_orders_.emplace(order.order_id, TrackedOrder{
            .order_id      = order.order_id,
            .price         = order.price,
            .total_qty     = order.quantity,
            .filled_qty    = 0,
            .account_id    = order.account_id,
            .instrument_id = order.instrument_id,
            .side          = order.side,
            .type          = order.type,
            .status        = OrderStatus::Open
        });

        return {order.order_id, RejectReason::None};
    }

    // 2. Validate & apply a Modify (Replace) Request
    [[nodiscard]] RiskDecision validate_modify(const ModifyOrderRequest& req) noexcept 
    {
        auto it = active_orders_.find(req.order_id);
        if (it == active_orders_.end()) 
        {
            return {req.order_id, RejectReason::UnknownOrder};
        }

        TrackedOrder& existing = it->second;
        if (!existing.is_working()) 
        {
            return {req.order_id, RejectReason::OrderNotActive};
        }

        if (existing.account_id != req.account_id) 
        {
            return {req.order_id, RejectReason::AccountMismatch};
        }

        // New total quantity must strictly exceed already-filled shares
        if (req.new_quantity <= existing.filled_qty) 
        {
            return {req.order_id, RejectReason::InvalidModifyQty};
        }

        const Quantity new_leaves_qty = req.new_quantity - existing.filled_qty;

        RejectReason reason = check_order_economics(
            existing.account_id,
            existing.instrument_id,
            existing.type,
            req.new_price,
            req.new_quantity,
            new_leaves_qty
        );

        if (reason != RejectReason::None) 
        {
            return {req.order_id, reason};
        }

        // Update tracked order state
        existing.price     = req.new_price;
        existing.total_qty = req.new_quantity;
        return {req.order_id, RejectReason::None};
    }

    // 3. Validate & apply a Cancel Request (Risk-reducing: bypasses halt/collar checks)
    [[nodiscard]] RiskDecision validate_cancel(const CancelOrderRequest& req) noexcept 
    {
        auto it = active_orders_.find(req.order_id);
        if (it == active_orders_.end()) 
        {
            return {req.order_id, RejectReason::UnknownOrder};
        }

        TrackedOrder& existing = it->second;
        if (!existing.is_working()) 
        {
            return {req.order_id, RejectReason::OrderNotActive};
        }

        if (existing.account_id != req.account_id) 
        {
            return {req.order_id, RejectReason::AccountMismatch};
        }

        existing.status = OrderStatus::Canceled;
        return {req.order_id, RejectReason::None};
    }

private:
    [[nodiscard]] RejectReason check_order_economics(
        AccountId    account_id,
        InstrumentId instrument_id,
        OrderType    type,
        Price        price,
        Quantity     total_qty,
        Quantity     leaves_qty) const noexcept
    {
        if (total_qty <= 0 || leaves_qty <= 0) 
        {
            return RejectReason::InvalidQuantity;
        }

        if (type == OrderType::Limit && price <= 0) 
        {
            return RejectReason::InvalidPrice;
        }

        const auto inst_it = instruments_.find(instrument_id);
        if (inst_it == instruments_.end()) 
        {
            return RejectReason::UnknownInstrument;
        }

        const auto acct_it = accounts_.find(account_id);
        if (acct_it == accounts_.end()) 
        {
            return RejectReason::UnknownAccount;
        }

        const InstrumentState& inst = inst_it->second;
        const AccountLimits&   acct = acct_it->second;

        if (inst.is_halted) 
        {
            return RejectReason::SymbolHalted;
        }

        if (!acct.is_active) 
        {
            return RejectReason::AccountSuspended;
        }

        // Tick-size alignment check for Limit orders
        if (type == OrderType::Limit && !passes_tick_size(price, inst.tick_size)) 
        {
            return RejectReason::InvalidTickSize;
        }

        if (total_qty > inst.max_order_qty) 
        {
            return RejectReason::MaxOrderQtyExceeded;
        }

        const Price effective_price = (type == OrderType::Limit)
            ? price
            : get_benchmark_price(inst);

        if (effective_price <= 0) 
        {
            return RejectReason::InvalidPrice;
        }

        // Notional is evaluated on the active/remaining risk exposure (leaves_qty)
        Notional leaves_notional = 0;
        if (!compute_notional_safe(effective_price, leaves_qty, leaves_notional)) 
        {
            return RejectReason::NotionalOverflow;
        }

        if (leaves_notional > inst.max_order_notional ||
            leaves_notional > acct.max_single_order_notional) 
        {
            return RejectReason::MaxNotionalExceeded;
        }

        if (type == OrderType::Limit && !passes_price_collar(price, inst)) 
        {
            return RejectReason::PriceCollarBreached;
        }

        return RejectReason::None;
    }

    [[nodiscard]] static constexpr bool passes_tick_size(Price price, Price tick_size) noexcept 
    {
        return tick_size > 0 && (price % tick_size == 0);
    }

    [[nodiscard]] static constexpr Price get_benchmark_price(const InstrumentState& inst) noexcept 
    {
        return (inst.last_trade_price > 0) ? inst.last_trade_price : inst.reference_price;
    }

    [[nodiscard]] static constexpr bool compute_notional_safe(
        Price price, Quantity qty, Notional& out_notional) noexcept
    {
        const __int128 raw = static_cast<__int128>(price) * static_cast<__int128>(qty);
        if (raw > INT64_MAX || raw < INT64_MIN) 
        {
            return false;
        }

        out_notional = static_cast<Notional>(raw);
        return true;
    }

    [[nodiscard]] static constexpr bool passes_price_collar(
        Price order_price, const InstrumentState& inst) noexcept
    {
        const Price ref = get_benchmark_price(inst);
        if (ref <= 0) return false;

        const __int128 max_dev = (static_cast<__int128>(ref) * inst.collar_bps) / 10000;
        const __int128 diff = (order_price > ref)
            ? static_cast<__int128>(order_price - ref)
            : static_cast<__int128>(ref - order_price);

        return diff <= max_dev;
    }

    std::unordered_map<InstrumentId, InstrumentState> instruments_;
    std::unordered_map<AccountId, AccountLimits>      accounts_;
    std::unordered_map<OrderId, TrackedOrder>         active_orders_;
};

} // namespace risk

///////////////////////////////////////////////////////////////

int main() 
{
    using namespace risk;

    PreTradeRiskEngine engine;

    // Tick size = 0.0500 (500 units)
    engine.upsert_instrument(InstrumentState{
        .instrument_id      = 101,
        .last_trade_price   = 150 * PRICE_SCALE,
        .reference_price    = 150 * PRICE_SCALE,
        .tick_size          = 500, // 0.05 increments
        .max_order_qty      = 1000,
        .max_order_notional = 100000 * PRICE_SCALE,
        .collar_bps         = 500,
        .is_halted          = false
    });

    engine.upsert_account(AccountLimits{
        .account_id                = 1,
        .max_single_order_notional = 50000 * PRICE_SCALE,
        .is_active                 = true
    });

    // 1. Bad tick size: 150.02 (not divisible by 0.05) -> INVALID_TICK_SIZE
    Order bad_tick{
        .order_id = 1001, .timestamp_ns = 1,
        .price = 150 * PRICE_SCALE + 200, .quantity = 100,
        .account_id = 1, .instrument_id = 101,
        .side = Side::Buy, .type = OrderType::Limit
    };
    std::cout << "1. Bad tick:   " << to_string(engine.validate_new(bad_tick).reason) << '\n';

    // 2. Valid order: 150.05, qty 100 -> ACCEPTED
    Order good_order = bad_tick;
    good_order.order_id = 1002;
    good_order.price    = 150 * PRICE_SCALE + 500;
    std::cout << "2. Valid new:  " << to_string(engine.validate_new(good_order).reason) << '\n';

    // 3. Simulate partial fill of 60 shares
    engine.on_fill(1002, 60);

    // 4. Invalid modify: reducing total qty to 50 (less than 60 filled) -> INVALID_MODIFY_QTY
    ModifyOrderRequest bad_mod{
        .order_id = 1002, .timestamp_ns = 2,
        .new_price = 150 * PRICE_SCALE + 500, .new_quantity = 50,
        .account_id = 1
    };
    std::cout << "3. Bad modify: " << to_string(engine.validate_modify(bad_mod).reason) << '\n';

    // 5. Valid modify: raising price to 151.00 and total qty to 120 -> ACCEPTED
    ModifyOrderRequest good_mod{
        .order_id = 1002, .timestamp_ns = 3,
        .new_price = 151 * PRICE_SCALE, .new_quantity = 120,
        .account_id = 1
    };
    std::cout << "4. Good mod:   " << to_string(engine.validate_modify(good_mod).reason) << '\n';

    // 6. Cancel remaining 60 shares -> ACCEPTED
    CancelOrderRequest cancel_req{.order_id = 1002, .timestamp_ns = 4, .account_id = 1};
    std::cout << "5. Cancel:     " << to_string(engine.validate_cancel(cancel_req).reason) << '\n';

    // 7. Duplicate cancel on already-canceled order -> ORDER_NOT_ACTIVE
    std::cout << "6. Re-cancel:  " << to_string(engine.validate_cancel(cancel_req).reason) << '\n';

    return 0;
}