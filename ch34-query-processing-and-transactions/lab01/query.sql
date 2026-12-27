-- query.sql - a customer's 2025 orders, looked up by e-mail address typed in any case
SELECT o.order_date, o.amount
FROM customers c JOIN orders o ON o.customer_id = c.id
WHERE lower(c.email) = 'user4242@example.com' AND o.order_date >= date '2025-01-01'
ORDER BY o.order_date;
