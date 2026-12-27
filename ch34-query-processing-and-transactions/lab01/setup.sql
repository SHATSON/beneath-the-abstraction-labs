-- setup.sql - a small shop: 100,000 customers, 2,000,000 orders. City and country are
-- correlated on purpose (every city belongs to exactly one country).
DROP TABLE IF EXISTS orders, customers;
CREATE TABLE customers (id int PRIMARY KEY, email text NOT NULL, city text, country text);
CREATE TABLE orders (id bigint PRIMARY KEY, customer_id int NOT NULL, order_date date NOT NULL,
                     amount numeric(10,2) NOT NULL);
SELECT setseed(0.42);
INSERT INTO customers
SELECT i, 'User' || i || '@Example.com', 'city' || (i % 500), 'country' || (i % 500 / 10)
FROM generate_series(1, 100000) i;
INSERT INTO orders
SELECT i, 1 + (random() * 99999)::int, date '2024-01-01' + (random() * 730)::int, (random() * 500)::numeric(10,2)
FROM generate_series(1, 2000000) i;
VACUUM ANALYZE customers, orders;
